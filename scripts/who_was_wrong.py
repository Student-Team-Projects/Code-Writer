"""Which model's solutions were wrong, judged against a solution that Codeforces accepted (free, no requests).

    python scripts/who_was_wrong.py > results/final/who-was-wrong.csv

For every problem of the pool experiments that has an accepted solution, compares the saved answers of all five
samples on the small and medium inputs with that solution's. Needs the local runs/ folder. "same" does not prove
that Codeforces would accept the solution; the column `codeforces` holds the verdict when it was submitted.
"""
import csv
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RUNS = ["pools-hard13", "final", "final-hard"]


def answers(problem: Path, sample: str) -> dict:
    found = {}
    for pool in ("DDD-full", "DDG-full", "DGL-full"):
        for size in ("small", "medium"):
            folder = problem / pool / "out" / sample / size
            for f in folder.iterdir() if folder.is_dir() else []:
                if f.name.isdigit():
                    found[size, f.name] = f.read_text(encoding="utf-8", errors="replace").split()
    return found


def main() -> int:
    verdicts = {}
    for path in [ROOT / "results/pools-hard13/codeforces-verdicts.csv", *(ROOT / "results/final").glob("codeforces-*.csv")]:
        with open(path, encoding="utf-8", newline="") as f:
            verdicts.update({(r["problem"].replace("/", ""), r["sample"]): r["verdict"] for r in csv.DictReader(f)})
    out = csv.writer(sys.stdout, lineterminator="\n")
    out.writerow(["problem", "sample", "result", "small_differ", "medium_differ", "codeforces"])
    for run in RUNS:
        for problem in sorted((ROOT / "runs" / run).glob("*/pool")):
            problem = problem.parent
            samples = sorted(p.name for p in (problem / "pool").iterdir())
            good = [s for s in samples if verdicts.get((problem.name, s)) == "OK"]
            if not good:
                continue
            reference = answers(problem, good[0])
            for s in samples:
                state = json.loads((problem / "pool" / s / "result.json").read_text(encoding="utf-8"))
                verdict = verdicts.get((problem.name, s), "")
                if not state["accepted"]:
                    out.writerow([problem.name, s, "failed the examples", "", "", verdict])
                    continue
                mine = answers(problem, s)
                # a run that hit a limit leaves no or partial output, so it differs as well
                bad = [size for (size, name), text in reference.items() if mine.get((size, name)) != text]
                out.writerow([problem.name, s, "differs" if bad else "same", bad.count("small"), bad.count("medium"), verdict])
    return 0


if __name__ == "__main__":
    sys.exit(main())
