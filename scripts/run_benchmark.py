"""Run the solver on benchmark problems and score the answers on the hidden tests.

    python scripts/run_benchmark.py                       # 20 dev problems, all models in codewriter.json
    python scripts/run_benchmark.py -n 40 --split test
    python scripts/run_benchmark.py --problems 2009A 2061C
    python scripts/run_benchmark.py --out runs/A-gemini --resume   # continue an interrupted run

This is configuration A of the plan: the current loop (generate, compile, run the examples, ask the model
to fix) with no extra checks. For every problem it records whether the loop accepted its answer (it passed
the examples) and whether that answer really is correct (it passed all hidden tests).

Each problem is solved in a copy under <out>/<model>/<id>/, so the benchmark folder stays clean and every
generated main.cpp is kept. Results go to <out>/<model>/results.jsonl (one line per problem) and a table in
<out>/summary.md. Run it in Docker so time and memory limits are enforced.
"""
import argparse
import json
import shutil
import sys
import time
from datetime import datetime
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "src"))

from CodeWriter.core.solver import Solver  # noqa: E402
from CodeWriter.utils.config_loader import Config  # noqa: E402
from CodeWriter.utils.exceptions import ConfigurationException, SolverException  # noqa: E402
from CodeWriter.utils.logger import get_logger  # noqa: E402

logger = get_logger("benchmark")
# What the solver may see; hidden tests are never copied
VISIBLE = ("problem_description.txt", "limits.json", "tests_public")


def pick(manifest: dict, split: str, n: int) -> list:
    """n problems of one split, spread evenly over the rating range (deterministic)."""
    pool = sorted((p for p in manifest["problems"] if p["split"] == split), key=lambda p: (p["rating"], p["id"]))
    if n >= len(pool):
        return pool
    return [pool[round(i * (len(pool) - 1) / (n - 1))] for i in range(n)] if n > 1 else pool[:1]


def solve(workdir: Path, model: dict, cache_tag: str = "sample-1") -> dict:
    """The attempt loop from src/main.py, plus timing and token counts."""
    started = time.monotonic()
    solver = Solver(str(workdir), model, cache_tag=cache_tag)
    result = {"accepted": False, "attempts": 0, "api_error": None}
    for attempt in range(1, solver.max_attempts + 1):
        result["attempts"] = attempt
        try:
            solver.begin_chat() if attempt == 1 else solver.continue_chat()
        except SolverException as e:
            result["api_error"] = str(e)[:300]
            break
        if solver.validate_public() and solver.validate_secret():
            result["accepted"] = True
            break
    usage = solver.client.usage if solver.client else {}
    result.update({k: usage.get(k, 0) for k in ("requests", "retries", "cache_hits", "input_tokens", "output_tokens")})
    result["solve_time_s"] = round(time.monotonic() - started, 1)
    result["last_failure"] = None if result["accepted"] else (solver.last_error or {}).get("failure_type")
    return result


INVALID_TESTS = ROOT / "benchmark" / "invalid_tests.json"


def valid_hidden(hidden: Path, workdir: Path) -> Path:
    """The hidden tests minus those listed in benchmark/invalid_tests.json (tests that break the statement's
    constraints, see scripts/audit_hidden_tests.py). Returns `hidden` itself when nothing is excluded, else a
    folder of symlinks to the valid tests."""
    if not INVALID_TESTS.is_file():
        return hidden
    excluded = set(json.loads(INVALID_TESTS.read_text(encoding="utf-8")).get(hidden.name, {}).get("tests", []))
    if not excluded:
        return hidden
    view = workdir / "hidden_valid"
    if view.exists():
        shutil.rmtree(view)
    for sub in ("in", "expected"):
        (view / sub).mkdir(parents=True)
        for test in (hidden / sub).iterdir():
            if test.name not in excluded:
                (view / sub / test.name).symlink_to(test.resolve())
    return view


def score(workdir: Path, hidden: Path, model: dict) -> dict:
    """Run the final main.cpp on every valid hidden test."""
    solver = Solver(str(workdir), model)
    if not (workdir / "main.cpp").is_file():
        return {"correct": False, "hidden_failure": "no solution"}
    hidden = valid_hidden(hidden, workdir)
    if solver.validate(str(hidden), True):
        return {"correct": True, "hidden_failure": None, "soft_tle": len(solver.soft_tle)}
    err = solver.last_error or {}
    return {"correct": False, "hidden_failure": err.get("failure_type"),
            "hidden_test": Path(err.get("input", "")).name or None}


def summary_table(rows: list, model_name: str) -> str:
    n = len(rows)
    accepted = sum(r["accepted"] for r in rows)
    correct = sum(r["correct"] for r in rows)
    false_ok = sum(r["accepted"] and not r["correct"] for r in rows)
    api = sum(bool(r["api_error"]) for r in rows)
    tokens = sum(r["input_tokens"] + r["output_tokens"] for r in rows)
    lines = [
        f"## {model_name}",
        "",
        f"- Problems: {n}",
        f"- Correct (passed all hidden tests): **{correct}/{n}**",
        f"- Accepted by the loop (passed the examples): {accepted}/{n}",
        f"- Accepted but wrong on hidden tests: {false_ok}"
        + (f" ({false_ok / accepted:.0%} of accepted)" if accepted else ""),
        f"- Stopped by API errors: {api}",
        f"- Tokens: {tokens:,} in total, {tokens // max(n, 1):,} per problem",
        f"- Solve time: {sum(r['solve_time_s'] for r in rows) / max(n, 1):.0f} s per problem",
        "",
        "| Problem | Rating | Attempts | Accepted | Correct | Why not |",
        "|---|---|---|---|---|---|",
    ]
    for r in sorted(rows, key=lambda r: (r["rating"], r["id"])):
        why = r["api_error"] and "API error" or r["hidden_failure"] or (r["last_failure"] if not r["accepted"] else "")
        lines.append(f"| {r['id']} | {r['rating']} | {r['attempts']} | {'yes' if r['accepted'] else 'no'} "
                     f"| {'yes' if r['correct'] else 'no'} | {why or ''} |")
    return "\n".join(lines) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-c", "--config", help="config file (default: ./codewriter.json)")
    ap.add_argument("-m", "--model", help="run only this model from the config")
    ap.add_argument("--split", choices=("dev", "test"), default="dev")
    ap.add_argument("-n", type=int, default=20, help="number of problems (default 20)")
    ap.add_argument("--problems", nargs="+", help="run exactly these problems (ids or folder names)")
    ap.add_argument("--benchmark", type=Path, default=ROOT / "benchmark")
    ap.add_argument("--out", type=Path, help="output folder (default: runs/<date-time>)")
    ap.add_argument("--resume", action="store_true",
                    help="skip problems already in results.jsonl (except those stopped by an API error)")
    args = ap.parse_args()

    try:
        models = Config.load(args.config).models(args.model)
    except ConfigurationException as e:
        logger.error(f"❌ {e}")
        return 2

    manifest = json.loads((args.benchmark / "manifest.json").read_text(encoding="utf-8"))
    if args.problems:
        wanted = {p.replace("/", "") for p in args.problems}
        problems = [p for p in manifest["problems"] if p["folder"] in wanted]
    else:
        problems = pick(manifest, args.split, args.n)
    out = args.out or ROOT / "runs" / datetime.now().strftime("%Y%m%d-%H%M%S")
    out.mkdir(parents=True, exist_ok=True)
    logger.info(f"{len(problems)} problems × {len(models)} model(s) → {out}")

    summaries = []
    for model in models:
        model_dir = out / model["name"]
        model_dir.mkdir(exist_ok=True)
        results_file = model_dir / "results.jsonl"
        done = {}
        if args.resume and results_file.exists():
            # Problems cut short by an API or network error are run again
            done = {r["id"]: r for r in map(json.loads, results_file.read_text(encoding="utf-8").splitlines())
                    if not r["api_error"]}
        elif results_file.exists():
            results_file.unlink()

        rows = list(done.values())
        if args.resume:  # rewrite the file without the rows that will be redone
            results_file.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8")
        for k, p in enumerate(problems, 1):
            if p["id"] in done:
                continue
            logger.info(f"[{model['name']} {k}/{len(problems)}] {p['id']} (rating {p['rating']})")
            workdir = model_dir / p["folder"]
            if workdir.exists():
                shutil.rmtree(workdir)
            workdir.mkdir()
            for name in VISIBLE:
                src = args.benchmark / "problems" / p["folder"] / name
                (shutil.copytree if src.is_dir() else shutil.copy)(src, workdir / name)

            row = {"id": p["id"], "rating": p["rating"], "model": model["name"]}
            row.update(solve(workdir, model))
            row.update(score(workdir, args.benchmark / "hidden" / p["folder"], model))
            rows.append(row)
            with results_file.open("a", encoding="utf-8") as f:
                f.write(json.dumps(row) + "\n")
            logger.info(f"   → accepted={row['accepted']} correct={row['correct']} attempts={row['attempts']}"
                        + (f" ({row['hidden_failure']})" if row.get("hidden_failure") else ""))
        summaries.append(summary_table(rows, model["name"]))

    header = (f"# Benchmark run {out.name}\n\nConfiguration A: current loop, no extra checks. "
              f"Split: {'custom list' if args.problems else args.split}, dataset revision "
              f"{manifest['revision'][:10]}.\n\n")
    (out / "summary.md").write_text(header + "\n".join(summaries), encoding="utf-8")
    print("\n" + header + "\n".join(summaries))
    return 0


if __name__ == "__main__":
    sys.exit(main())
