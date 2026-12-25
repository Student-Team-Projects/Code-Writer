"""A model writes a helper program (validator, generator, brute force); we compile and check it, and send
problems back for a fix, like the solver's loop does for solutions."""
import json
import os
import subprocess
import time
from dataclasses import dataclass
from pathlib import Path
from typing import Callable, Optional, Sequence

from ..core.client import Client
from ..core.compiler import Compiler
from ..core.solver import extract_code
from ..utils.config_loader import Config
from ..utils.exceptions import CompilationError
from ..utils.logger import get_logger

logger = get_logger(__name__)
PROJECT_ROOT = Path(__file__).resolve().parents[3]
PROMPTS = PROJECT_ROOT / "config" / "prompts" / "verify"
# Helper programs need not be warning-free; only real errors matter
HELPER_FLAGS = ["-Wno-error"]
# A brute force over 2^k cases with `1 << k` does not get slow on a big input: k = 303 overflows, it tries a
# fraction of the cases and quickly prints a wrong answer. With these flags it stops with an error instead.
BRUTE_FLAGS = HELPER_FLAGS + ["-fsanitize=shift,signed-integer-overflow,float-cast-overflow",
                              "-fno-sanitize-recover=all"]


def prompt(name: str, **values) -> str:
    text = (PROMPTS / f"{name}.txt").read_text(encoding="utf-8")
    for key, value in values.items():
        text = text.replace("{" + key + "}", value)
    return text


def normalize(output: str) -> str:
    """Outputs are compared ignoring whitespace differences, as the tester does."""
    return " ".join(output.split())


@dataclass
class Run:
    ok: bool
    stdout: str
    stderr: str
    time: float
    status: str  # "OK", "TLE", "RE" (non-zero exit or signal)

    @property
    def overflow(self) -> bool:
        """Stopped by BRUTE_FLAGS: the input is too big for this program, its answer would mean nothing."""
        return self.status == "RE" and "runtime error: " in self.stderr


def run(binary: str, args: Sequence[str] = (), stdin: str = "", timeout: float = 10.0) -> Run:
    """Run a helper program (no memory limit; solutions go through the solver's Runner instead)."""
    start = time.monotonic()
    try:
        p = subprocess.run([binary, *args], input=stdin, capture_output=True, text=True, timeout=timeout)
    except subprocess.TimeoutExpired as e:
        out = e.stdout.decode() if isinstance(e.stdout, bytes) else (e.stdout or "")
        return Run(False, out, "timed out", time.monotonic() - start, "TLE")
    elapsed = time.monotonic() - start
    status = "OK" if p.returncode == 0 else "RE"
    return Run(p.returncode == 0, p.stdout, p.stderr, elapsed, status)


def short(text: str, limit: int = 600) -> str:
    text = text.strip()
    return text if len(text) <= limit else text[:limit] + f"\n... ({len(text) - limit} more characters)"


class ProgramAgent:
    """One model conversation that ends with a compiled program which passes `check`, or with nothing."""

    def __init__(self, role: str, model: dict, workdir: Path, debug: bool = False,
                 flags: Sequence[str] = tuple(HELPER_FLAGS)):
        self.role = role
        self.model = model
        self.workdir = workdir
        self.debug = debug
        self.flags = list(flags)
        self.usage = {}
        self.attempts = 0
        self.last_problem: Optional[str] = None

    def build(self, task: str, check: Callable[[str], Optional[str]], max_fixes: int = 3) -> Optional[str]:
        """`check(binary)` returns None if the program is fine, else a description sent back to the model."""
        config = Config()
        params = self.model["parameters"]
        client = Client(
            base_url=self.model.get("base_url"),
            system=prompt("system", **{k: str(v) for k, v in config.get("environment").items()}),
            model=self.model["model"],
            provider=self.model["provider"],
            api_key=self.model.get("api_key") or None,
            num_ctx=params.get("num_ctx") or 12288,
            think=params.get("think") or False,
            debug=self.debug,
            cache_tag=self.role,
            options=self.model.get("options"),
        )
        self.workdir.mkdir(parents=True, exist_ok=True)
        source = self.workdir / f"{self.role}.cpp"
        message = task
        try:
            for attempt in range(1, max_fixes + 2):
                self.attempts = attempt
                logger.info(f"🛠️  {self.role}: attempt {attempt}")
                source.write_text(extract_code(client.chat(message)), encoding="utf-8")
                try:
                    binary = Compiler().compile(str(source), flags=self.flags)
                except CompilationError as e:
                    self.last_problem = f"It does not compile:\n{short(str(e), 1500)}"
                else:
                    self.last_problem = check(binary)
                    if self.last_problem is None:
                        logger.info(f"✅ {self.role} is ready ({attempt} attempt(s))")
                        return binary
                logger.warning(f"{self.role}: {self.last_problem.splitlines()[0]}")
                message = prompt("fix", details=self.last_problem)
                client.next_reason = self.last_problem.splitlines()[0][:200]
            logger.error(f"❌ {self.role}: gave up after {self.attempts} attempt(s)")
            return None
        finally:
            self.usage = dict(client.usage)
            transcript = dict(client.transcript(), result="ready" if self.last_problem is None else "gave up")
            (self.workdir / f"{self.role}.transcript.json").write_text(
                json.dumps(transcript, indent=2, ensure_ascii=False), encoding="utf-8")
