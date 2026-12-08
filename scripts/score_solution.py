"""Score a benchmark problem's main.cpp on its hidden tests.

    python scripts/score_solution.py <problem_id_or_folder> [...] [--benchmark benchmark]

Compiles benchmark/problems/<id>/main.cpp (the solver's last answer) and runs it on
benchmark/hidden/<id> with the problem's time and memory limits. Prints one line per problem.
Run it in Docker for real memory limits. The solver itself never reads the hidden tests; only this does.
"""
import argparse
import json
import os
import tempfile
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "src"))

from CodeWriter.core.solver import Solver  # noqa: E402
from CodeWriter.utils.config_loader import Config  # noqa: E402

# Solver needs a model entry, but scoring never calls the model
NO_MODEL = {"name": "score", "provider": "ollama", "model": "-", "base_url": "-", "parameters": {"max_attempts": 1}}


def score(problem_dir: Path, hidden_dir: Path) -> str:
    solver = Solver(str(problem_dir), NO_MODEL)
    if not os.path.isfile(solver.solution_path):
        return "no main.cpp"
    if solver.validate(str(hidden_dir), True):
        n = len(os.listdir(hidden_dir / "in"))
        slow = f", {len(solver.soft_tle)} over soft TL" if solver.soft_tle else ""
        return f"PASSED all {n} hidden tests{slow}"
    err = solver.last_error
    test = os.path.basename(err.get("input", "")) or "-"
    return f"FAILED: {err['failure_type']} (hidden test {test})"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("problems", nargs="+", help="problem ids (2009/A) or folder names (2009A)")
    ap.add_argument("--benchmark", type=Path, default=Path("benchmark"))
    args = ap.parse_args()

    # Use only the built-in defaults (paths, compiler flags), whatever the user's codewriter.json says
    with tempfile.TemporaryDirectory() as tmp:
        cfg = os.path.join(tmp, "codewriter.json")
        with open(cfg, "w") as f:
            json.dump({"model": {k: v for k, v in NO_MODEL.items() if k != "parameters"},
                       "parameters": NO_MODEL["parameters"]}, f)
        Config.load(cfg)
    failed = 0
    for p in args.problems:
        folder = p.replace("/", "")
        result = score(args.benchmark / "problems" / folder, args.benchmark / "hidden" / folder)
        failed += not result.startswith("PASSED")
        print(f"{folder:8} {result}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
