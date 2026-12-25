"""Verification without known answers (stage 1 of the plan).

1. Validator agent: checks the input format and constraints; must accept every example.
2. Generator agent: random inputs of three sizes (small, medium, max); inputs the validator rejects are dropped.
3. Brute-force agent: an obviously correct slow solution; must pass the examples; run on small and medium
   inputs, skipping those it does not finish in time or that make its numbers overflow.
4. Grouping: every solution of the pool runs on all small and medium inputs; solutions with identical
   outputs form a group.
5. Verdict: "vouch" only if the largest group is a large enough share of the pool, agrees with the brute
   force on every small input, and one of its solutions fits the time and memory limits on the max inputs.
   Otherwise "not sure". The report says why.
"""
import json
import logging
from collections import defaultdict
from dataclasses import dataclass, field, asdict
from pathlib import Path
from typing import Dict, List, Optional

from ..core.compiler import Compiler
from ..core.runner import Runner
from ..utils.config_loader import Config, resolve_limits
from ..utils.exceptions import ExecutionError, SolverException
from ..utils.logger import get_logger
from .agent import BRUTE_FLAGS, HELPER_FLAGS, ProgramAgent, normalize, prompt, run, short

logger = get_logger(__name__)
SIZES = ("small", "medium", "max")


@dataclass
class Settings:
    small: int = 30            # number of small inputs (also the brute-force inputs)
    medium: int = 10
    max: int = 2
    threshold: float = 0.5     # the largest group must hold at least this share of the pool
    min_group: int = 1         # the largest group must also have this many members
    max_fixes: int = 3         # fix requests per helper program
    tool_timeout: float = 10.0  # seconds for generator, validator and brute force runs
    # Ablations (plan, stage 3): switch single checks off to measure what each one contributes
    use_validator: bool = True
    use_brute: bool = True
    use_max_test: bool = True
    # Stricter time check: a separate agent writes worst-case max inputs (0 = off), and every member of the
    # largest group is timed on all max inputs; the fastest one within the time limit is chosen.
    hard_max: int = 0
    max_test_all: bool = False


@dataclass
class Report:
    problem: str
    verdict: str = "not sure"
    reason: str = ""
    pool: List[str] = field(default_factory=list)
    groups: List[List[str]] = field(default_factory=list)
    chosen: Optional[str] = None
    inputs: Dict[str, int] = field(default_factory=dict)
    brute: Dict = field(default_factory=dict)
    max_test: Dict = field(default_factory=dict)
    max_time: Dict = field(default_factory=dict)  # slowest run on the max inputs, per timed solution
    disagreements: List[Dict] = field(default_factory=list)
    agents: Dict = field(default_factory=dict)
    share: float = 0.0           # largest group / pool
    checks_passed: bool = False  # every check except the group-share threshold passed


def examples(problem_dir: Path):
    tests = problem_dir / "tests_public"
    return [((tests / "in" / n.name).read_text(encoding="utf-8"), (tests / "expected" / n.name).read_text(encoding="utf-8"))
            for n in sorted((tests / "in").iterdir(), key=lambda p: p.name)]


class Verifier:
    def __init__(self, problem_dir: Path, workdir: Path, model: dict, brute_model: Optional[dict] = None,
                 settings: Optional[Settings] = None, debug: bool = False, helpers: Optional[Path] = None):
        self.problem_dir = problem_dir
        self.workdir = workdir
        self.model = model
        self.brute_model = brute_model or model
        self.s = settings or Settings()
        self.debug = debug
        self.helpers = helpers  # folder with ready validator.cpp / generator.cpp / brute.cpp (skips the model)
        self.statement = (problem_dir / "problem_description.txt").read_text(encoding="utf-8")
        self.examples = examples(problem_dir)
        config = Config()
        self.limits = resolve_limits(config.get("limits"), str(problem_dir), config.get("path", "limits_file"))
        self.report = Report(problem=problem_dir.name)
        # The runner logs every run; with hundreds of runs only failures are worth showing
        logging.getLogger("CodeWriter.core.runner").setLevel(logging.WARNING)

    # ------------------------------------------------------------------ helper programs

    def _agent(self, role: str, model: dict, task: str, check) -> Optional[str]:
        flags = BRUTE_FLAGS if role == "brute" else HELPER_FLAGS
        ready = self.helpers / f"{role}.cpp" if self.helpers else None
        if ready and ready.is_file():
            binary = Compiler().compile(str(ready), output_dir=str(self.workdir / "agents" / role), flags=flags)
            problem = check(binary)
            self.report.agents[role] = {"model": f"ready file {ready}", "ok": problem is None, "attempts": 0,
                                        "last_problem": problem}
            if problem:
                logger.error(f"❌ {role} from {ready}: {problem.splitlines()[0]}")
            return None if problem else binary
        agent = ProgramAgent(role, model, self.workdir / "agents", self.debug, flags)
        try:
            binary = agent.build(task, check, self.s.max_fixes)
        except SolverException as e:  # the model could not be reached (after the client's retries)
            logger.error(f"❌ {role}: {str(e)[:200]}")
            binary, agent.last_problem = None, f"API error: {str(e)[:300]}"
        self.report.agents[role] = {"model": model["name"], "ok": binary is not None, "attempts": agent.attempts,
                                    "last_problem": None if binary else agent.last_problem, **agent.usage}
        return binary

    def build_validator(self) -> Optional[str]:
        def check(binary: str) -> Optional[str]:
            for i, (inp, _) in enumerate(self.examples, 1):
                r = run(binary, stdin=inp, timeout=self.s.tool_timeout)
                if not r.ok:
                    return (f"It rejects example input {i}, which is valid by definition. Its message: "
                            f"{short(r.stderr, 300) or '(none)'}\nThe input:\n{short(inp)}")
            # Cheap checks that it validates anything at all
            if run(binary, stdin="", timeout=self.s.tool_timeout).ok:
                return "It accepts an empty input, which is not valid."
            junk = self.examples[0][0].rstrip() + "\n123456789\n"
            if run(binary, stdin=junk, timeout=self.s.tool_timeout).ok:
                return ("It accepts example input 1 followed by an extra token `123456789`; nothing may follow "
                        "the last token of a valid input.")
            return None
        return self._agent("validator", self.model, prompt("validator", statement=self.statement), check)

    def build_generator(self, validator: Optional[str]) -> Optional[str]:
        def check(binary: str) -> Optional[str]:
            for size in SIZES:
                seen = set()
                for seed in ("1", "2", "3"):
                    r = run(binary, [size, seed], timeout=self.s.tool_timeout)
                    if not r.ok:
                        why = "took longer than 10 seconds" if r.status == "TLE" else f"failed: {short(r.stderr, 300)}"
                        return f"`./gen {size} {seed}` {why}"
                    if not r.stdout.strip():
                        return f"`./gen {size} {seed}` printed nothing."
                    v = run(validator, stdin=r.stdout, timeout=self.s.tool_timeout) if validator else None
                    if v is not None and not v.ok:
                        return (f"`./gen {size} {seed}` printed an input that breaks the constraints: "
                                f"{short(v.stderr, 300) or 'rejected by the validator'}\nThe input:\n{short(r.stdout)}")
                    seen.add(r.stdout)
                if size != "max" and len(seen) == 1:
                    return f"`./gen {size} 1`, `./gen {size} 2` and `./gen {size} 3` print the same test; use the seed."
            return None
        return self._agent("generator", self.model, prompt("generator", statement=self.statement), check)

    def build_hard(self, validator: Optional[str]) -> Optional[str]:
        def check(binary: str) -> Optional[str]:
            seen = set()
            for seed in ("1", "2", "3"):
                r = run(binary, [seed], timeout=self.s.tool_timeout)
                if not r.ok:
                    why = "took longer than 10 seconds" if r.status == "TLE" else f"failed: {short(r.stderr, 300)}"
                    return f"`./hard {seed}` {why}"
                if not r.stdout.strip():
                    return f"`./hard {seed}` printed nothing."
                v = run(validator, stdin=r.stdout, timeout=self.s.tool_timeout) if validator else None
                if v is not None and not v.ok:
                    return (f"`./hard {seed}` printed an input that breaks the constraints: "
                            f"{short(v.stderr, 300) or 'rejected by the validator'}\nThe input:\n{short(r.stdout)}")
                seen.add(r.stdout)
            if len(seen) == 1:
                return "`./hard 1`, `./hard 2` and `./hard 3` print the same test; use the seed to pick a family."
            return None
        return self._agent("hard", self.model, prompt("hard", statement=self.statement), check)

    def build_brute(self) -> Optional[str]:
        def check(binary: str) -> Optional[str]:
            for i, (inp, expected) in enumerate(self.examples, 1):
                r = run(binary, stdin=inp, timeout=self.s.tool_timeout)
                if not r.ok:
                    why = "takes longer than 10 seconds" if r.status == "TLE" else f"fails: {short(r.stderr, 300)}"
                    return f"On example {i} it {why}.\nThe input:\n{short(inp)}"
                if normalize(r.stdout) != normalize(expected):
                    return (f"Wrong answer on example {i}.\nInput:\n{short(inp)}\nYour output:\n{short(r.stdout)}\n"
                            f"Expected:\n{short(expected)}")
            return None
        return self._agent("brute", self.brute_model, prompt("brute", statement=self.statement), check)

    # ------------------------------------------------------------------ inputs

    def make_inputs(self, generator: str, validator: Optional[str]) -> Dict[str, List[Path]]:
        inputs = {size: [] for size in SIZES}
        seen = set()
        rejected = 0
        for size in SIZES:
            folder = self.workdir / "inputs" / size
            folder.mkdir(parents=True, exist_ok=True)
            for seed in range(1, getattr(self.s, size) + 1):
                r = run(generator, [size, str(seed)], timeout=self.s.tool_timeout)
                if not r.ok or not r.stdout.strip() or r.stdout in seen:
                    continue
                if validator and not run(validator, stdin=r.stdout, timeout=self.s.tool_timeout).ok:
                    rejected += 1
                    continue
                seen.add(r.stdout)
                path = folder / str(seed)
                path.write_text(r.stdout, encoding="utf-8")
                inputs[size].append(path)
        self._count_inputs(inputs, rejected)
        return inputs

    def make_hard_inputs(self, hard: str, validator: Optional[str], inputs: Dict[str, List[Path]]):
        folder = self.workdir / "inputs" / "hard"
        folder.mkdir(parents=True, exist_ok=True)
        inputs["hard"] = []
        seen = {p.read_text(encoding="utf-8") for p in inputs["max"]}
        for seed in range(1, self.s.hard_max + 1):
            r = run(hard, [str(seed)], timeout=self.s.tool_timeout)
            if not r.ok or not r.stdout.strip() or r.stdout in seen:
                continue
            if validator and not run(validator, stdin=r.stdout, timeout=self.s.tool_timeout).ok:
                self.report.inputs["rejected_by_validator"] += 1
                continue
            seen.add(r.stdout)
            path = folder / str(seed)
            path.write_text(r.stdout, encoding="utf-8")
            inputs["hard"].append(path)
        self.report.inputs["hard"] = len(inputs["hard"])

    def _count_inputs(self, inputs, rejected):
        self.report.inputs = {size: len(paths) for size, paths in inputs.items()}
        self.report.inputs["rejected_by_validator"] = rejected

    # ------------------------------------------------------------------ running solutions

    def run_solution(self, binary: str, inp: Path, name: str, runner: Runner, strict_time: bool = False) -> str:
        """Normalized output, or "<TLE>" / "<MLE>" / "<RE>" on failure. With strict_time, running longer than
        the time limit itself (not only the hard kill limit, which is twice as long) is a TLE too."""
        out = self.workdir / "out" / name / inp.parent.name / inp.name
        out.parent.mkdir(parents=True, exist_ok=True)
        try:
            result = runner.run(binary, str(inp), str(out), str(out) + ".err")
        except ExecutionError as e:
            if e.kind == "Time Limit Exceeded":
                self.report.max_time[name] = max(self.report.max_time.get(name, 0.0), self.limits["time_hard"])
            return {"Time Limit Exceeded": "<TLE>", "Memory Limit Exceeded": "<MLE>"}.get(e.kind, "<RE>")
        if strict_time:
            self.report.max_time[name] = round(max(self.report.max_time.get(name, 0.0), result.time), 3)
            if result.soft_tle:
                return "<TLE>"
        return normalize(out.read_text(encoding="utf-8", errors="replace"))

    def run_brute(self, brute: str, inp: Path):
        return run(brute, stdin=inp.read_text(encoding="utf-8"), timeout=self.s.tool_timeout)

    # ------------------------------------------------------------------ the whole pipeline

    def verify(self, solutions: Dict[str, str]) -> Report:
        """`solutions`: name -> compiled binary, the pool (only solutions that passed the examples)."""
        rep = self.report
        rep.pool = sorted(solutions)
        if not solutions:
            return self._finish("not sure", "the pool is empty: no solution passed the examples")

        validator = self.build_validator() if self.s.use_validator else None
        if self.s.use_validator and not validator:
            return self._finish("not sure", "no validator that accepts the examples")
        generator = self.build_generator(validator)
        if not generator:
            return self._finish("not sure", "no generator whose tests pass the validator")
        inputs = self.make_inputs(generator, validator)
        if self.s.hard_max and self.s.use_max_test:
            hard = self.build_hard(validator)
            if hard:  # without it the random max inputs are still checked
                self.make_hard_inputs(hard, validator, inputs)
        if not inputs["small"]:
            return self._finish("not sure", "no valid small inputs")
        brute = self.build_brute() if self.s.use_brute else None

        # Group the pool by its outputs on small and medium inputs
        runner = Runner(self.limits["time_soft"], self.limits["time_hard"], self.limits["memory"])
        checked = inputs["small"] + inputs["medium"]
        outputs = {name: [self.run_solution(b, i, name, runner) for i in checked] for name, b in solutions.items()}
        by_outputs = defaultdict(list)
        for name in sorted(solutions):
            by_outputs[tuple(outputs[name])].append(name)
        groups = sorted(by_outputs.items(), key=lambda kv: -len(kv[1]))
        rep.groups = [members for _, members in groups]
        best_outputs, best = groups[0]
        if any(o.startswith("<") for o in best_outputs):
            return self._finish("not sure", "the largest group fails (crashes or exceeds limits) on some inputs")
        share = len(best) / len(solutions)
        if len(groups) > 1:
            other_outputs, _ = groups[1]
            for inp, a, b in zip(checked, best_outputs, other_outputs):
                if a != b:
                    rep.disagreements.append({"input": str(inp.relative_to(self.workdir)), "largest_group": a[:200],
                                              "second_group": b[:200]})
                    if len(rep.disagreements) >= 3:
                        break

        # Compare with the brute force on every small and medium input it finishes in time. Medium inputs
        # matter: two identically wrong solutions can outvote a right one on inputs no small test hits.
        if self.s.use_brute and not brute:
            return self._finish("not sure", "no brute force that passes the examples")
        agree = {"small": 0, "medium": 0}
        timeouts = {"small": 0, "medium": 0}
        overflows = {"small": 0, "medium": 0}
        for inp, ours in zip(checked if brute else [], best_outputs):
            size = inp.parent.name
            r = self.run_brute(brute, inp)
            if r.status == "TLE":
                timeouts[size] += 1
                continue
            if r.overflow:
                overflows[size] += 1
                continue
            theirs = normalize(r.stdout) if r.ok else "<RE>"
            if theirs != ours:
                rep.brute = {"agree": agree, "timeouts": timeouts, "overflows": overflows,
                             "mismatch": str(inp.relative_to(self.workdir)),
                             "largest_group": ours[:200], "brute": theirs[:200]}
                return self._finish("not sure", f"the largest group disagrees with the brute force on {size} "
                                                f"input {inp.name}")
            agree[size] += 1
        rep.brute = {"agree": agree, "timeouts": timeouts, "overflows": overflows}
        if brute and agree["small"] == 0:
            return self._finish("not sure", "the brute force finished on none of the small inputs")

        # Time and memory on the max inputs: the first member of the group that fits them is chosen, or with
        # max_test_all the fastest member that fits them all within the time limit itself
        max_inputs = inputs["max"] + inputs.get("hard", [])
        if not self.s.use_max_test:
            rep.chosen = best[0]
        fitting = []
        for name in (best if self.s.use_max_test else []):
            results = [self.run_solution(solutions[name], i, name, runner, strict_time=self.s.max_test_all)
                       for i in max_inputs]
            rep.max_test[name] = [r if r.startswith("<") else "OK" for r in results]
            if all(not r.startswith("<") for r in results):
                fitting.append(name)
                if not self.s.max_test_all:
                    break
        if fitting:
            rep.chosen = min(fitting, key=lambda n: rep.max_time.get(n, 0.0))
        if self.s.use_max_test and not max_inputs:
            return self._finish("not sure", "no valid max-size inputs to check time and memory")
        if rep.chosen is None:
            return self._finish("not sure", "no solution of the largest group fits the limits on the max inputs")

        rep.share = share
        rep.checks_passed = True
        if share < self.s.threshold:
            return self._finish("not sure", f"the largest group is only {len(best)}/{len(solutions)} of the pool "
                                            f"(threshold {self.s.threshold:.0%})")
        if len(best) < self.s.min_group:
            return self._finish("not sure", f"only {len(best)} solution(s) in the largest group, "
                                            f"{self.s.min_group} must agree")
        parts = [f"{len(best)}/{len(solutions)} solutions agree on {len(checked)} inputs"]
        if brute:
            parts.append(f"match the brute force on {agree['small']} small and {agree['medium']} medium inputs")
        if self.s.use_max_test:
            hard_note = f" ({len(inputs['hard'])} worst-case)" if inputs.get("hard") else ""
            slower = ""
            if self.s.max_test_all:
                timed_out = [n for n in best if n not in fitting]
                slower = f"; too slow: {', '.join(timed_out)}" if timed_out else ""
            parts.append(f"{rep.chosen} fits the limits on {len(max_inputs)} max input(s){hard_note}{slower}")
        return self._finish("vouch", ", ".join(parts))

    def _finish(self, verdict: str, reason: str) -> Report:
        self.report.verdict = verdict
        self.report.reason = reason
        self.workdir.mkdir(parents=True, exist_ok=True)
        (self.workdir / "report.json").write_text(json.dumps(asdict(self.report), indent=2), encoding="utf-8")
        logger.info(f"{'✅ VOUCH' if verdict == 'vouch' else '🤔 NOT SURE'}: {reason}")
        return self.report
