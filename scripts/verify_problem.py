"""Solve one problem with a pool of solutions and decide, without known answers, whether to vouch for one.

    python scripts/verify_problem.py 2041M --pool 5 --score
    python scripts/verify_problem.py resources/factorial --solutions a.cpp b.cpp

The pool: --solutions takes ready C++ files; --pool N runs the current solve loop N times independently
(a stand-in until the real solution pool exists), each with at most --fixes fix requests. Only solutions
that pass the examples join the pool. Then the verifier builds a validator, a generator and a brute force,
groups the pool by outputs and gives the verdict (see src/CodeWriter/verify/pipeline.py).

--score (benchmark problems only) runs every pool solution on the hidden tests afterwards, to show whether
the verdict was right. The verifier itself never sees the hidden tests. Everything goes to
runs/verify/<problem>-<date-time>/, with report.json and score.json. Run it in Docker.
"""
import argparse
import json
import shutil
import sys
from datetime import datetime
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "src"))
sys.path.insert(0, str(ROOT / "scripts"))

from CodeWriter.core.compiler import Compiler  # noqa: E402
from CodeWriter.utils.config_loader import Config  # noqa: E402
from CodeWriter.utils.exceptions import CompilationError, ConfigurationException  # noqa: E402
from CodeWriter.utils.logger import get_logger  # noqa: E402
from CodeWriter.verify.pipeline import Settings, Verifier  # noqa: E402
from run_benchmark import VISIBLE, score, solve  # noqa: E402

logger = get_logger("verify")


def copy_visible(src: Path, dst: Path):
    dst.mkdir(parents=True, exist_ok=True)
    for name in VISIBLE:
        if (src / name).exists():
            (shutil.copytree if (src / name).is_dir() else shutil.copy)(src / name, dst / name)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("problem", help="benchmark problem id (2041M or 2041/M) or a problem folder")
    group = ap.add_mutually_exclusive_group()
    group.add_argument("--pool", type=int, default=5, help="solutions to generate (default 5)")
    group.add_argument("--solutions", nargs="+", type=Path, help="use these C++ files as the pool")
    ap.add_argument("--fixes", type=int, default=2, help="fix requests per pool solution (default 2)")
    ap.add_argument("-c", "--config", help="config file (default: ./codewriter.json)")
    ap.add_argument("-m", "--model", help="model from the config for the pool and the helper agents")
    ap.add_argument("--brute-model", help="another model from the config for the brute force (recommended)")
    ap.add_argument("--threshold", type=float, default=0.5, help="share of the pool the largest group needs")
    ap.add_argument("--hard-max", type=int, default=0,
                    help="worst-case max inputs from a separate agent (default 0 = off; 10 is a good value)")
    ap.add_argument("--max-test-all", action="store_true",
                    help="time every member of the largest group on the max inputs and choose the fastest; "
                         "running longer than the time limit counts as TLE")
    ap.add_argument("--score", action="store_true", help="afterwards, score the pool on the hidden tests")
    ap.add_argument("--benchmark", type=Path, default=ROOT / "benchmark")
    ap.add_argument("--out", type=Path)
    ap.add_argument("--debug", action="store_true", help="print every prompt sent to the models")
    ap.add_argument("--helpers", type=Path, help="folder with ready validator.cpp / generator.cpp / brute.cpp "
                                                  "to use instead of asking the model (for debugging)")
    args = ap.parse_args()

    try:
        config = Config.load(args.config)
        model = config.models(args.model)[0]
        brute_model = config.models(args.brute_model)[0] if args.brute_model else None
    except ConfigurationException as e:
        logger.error(f"❌ {e}")
        return 2

    folder = args.problem.replace("/", "")
    problem_dir = args.benchmark / "problems" / folder
    if not problem_dir.is_dir():
        problem_dir = Path(args.problem)
    hidden = args.benchmark / "hidden" / folder
    out = args.out or ROOT / "runs" / "verify" / f"{problem_dir.name}-{datetime.now():%Y%m%d-%H%M%S}"
    logger.info(f"Problem {problem_dir} → {out}")

    # The pool
    solutions, pool_log = {}, []
    if args.solutions:
        for i, src in enumerate(args.solutions, 1):
            d = out / "pool" / f"sol{i}"
            copy_visible(problem_dir, d)
            shutil.copy(src, d / "main.cpp")
            pool_log.append({"name": f"sol{i}", "source": str(src)})
    else:
        pool_model = dict(model, parameters=dict(model["parameters"], max_attempts=args.fixes + 1))
        for i in range(1, args.pool + 1):
            d = out / "pool" / f"sol{i}"
            copy_visible(problem_dir, d)
            logger.info(f"🧩 Pool solution {i}/{args.pool}")
            result = solve(d, pool_model, cache_tag=f"sample-{i}")
            pool_log.append({"name": f"sol{i}", **result})
            if not result["accepted"]:
                (d / "main.cpp").unlink(missing_ok=True)  # failed the examples: not in the pool
    for entry in pool_log:
        src = out / "pool" / entry["name"] / "main.cpp"
        if src.is_file():
            try:
                solutions[entry["name"]] = Compiler().compile(str(src), flags=["-Wno-error"])
            except CompilationError:
                pass
    logger.info(f"Pool: {len(solutions)} solution(s) pass the examples: {', '.join(sorted(solutions)) or '-'}")

    verifier = Verifier(problem_dir, out, model, brute_model, Settings(threshold=args.threshold, hard_max=args.hard_max,
                                                                   max_test_all=args.max_test_all), args.debug,
                        args.helpers)
    report = verifier.verify(solutions)

    if args.score and hidden.is_dir():
        scores = {name: score(out / "pool" / name, hidden, model) for name in sorted(solutions)}
        (out / "score.json").write_text(json.dumps({"pool": pool_log, "scores": scores}, indent=2), encoding="utf-8")
        correct = sorted(n for n, s in scores.items() if s["correct"])
        print(f"\nHidden tests: correct pool solutions: {', '.join(correct) or 'none'}")
        if report.chosen:
            print(f"Chosen {report.chosen}: {'CORRECT' if scores[report.chosen]['correct'] else 'WRONG'}")

    print(f"\nVerdict: {report.verdict.upper()} — {report.reason}")
    print(f"Groups: {report.groups}")
    print(f"Inputs: {report.inputs}, brute force: {report.brute}")
    print(f"Report: {out / 'report.json'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
