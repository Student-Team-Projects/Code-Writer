"""Check that the built benchmark is complete and consistent.

    python scripts/check_dataset.py [benchmark_dir]

For every problem in manifest.json it checks: statement and problem.json exist, limits are set,
public examples and hidden tests come in in/expected pairs with the same names and are non-empty,
and the hidden test count matches the manifest. Exits with code 1 if anything is wrong.
"""
import json
import sys
from collections import Counter
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from build_dataset import limits_for  # noqa: E402


def pairs(root: Path) -> tuple[list[str], list[str]]:
    names = sorted(p.name for p in (root / "in").iterdir())
    problems = []
    if names != sorted(p.name for p in (root / "expected").iterdir()):
        problems.append("in/ and expected/ differ")
    for n in names:
        if not (root / "in" / n).read_bytes().strip():
            problems.append(f"empty input {n}")
    return names, problems


def main() -> int:
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "benchmark")
    manifest = json.loads((out / "manifest.json").read_text(encoding="utf-8"))
    errors: list[str] = []
    totals = Counter()
    for m in manifest["problems"]:
        pdir, hdir = out / "problems" / m["folder"], out / "hidden" / m["folder"]
        meta = json.loads((pdir / "problem.json").read_text(encoding="utf-8"))
        if not (pdir / "problem_description.txt").read_text(encoding="utf-8").strip():
            errors.append(f"{m['id']}: empty statement")
        if not (meta["time_limit_s"] > 0 and meta["memory_limit_mb"] > 0):
            errors.append(f"{m['id']}: bad limits")
        if json.loads((pdir / "limits.json").read_text(encoding="utf-8")) != limits_for(
                meta["time_limit_s"], meta["memory_limit_mb"]):
            errors.append(f"{m['id']}: limits.json does not match problem.json")
        if meta["split"] != m["split"]:
            errors.append(f"{m['id']}: split differs from manifest")
        public, p_err = pairs(pdir / "tests_public")
        hidden, h_err = pairs(hdir)
        errors += [f"{m['id']}: public {e}" for e in p_err] + [f"{m['id']}: hidden {e}" for e in h_err]
        if not public:
            errors.append(f"{m['id']}: no public examples")
        if len(hidden) != m["official_tests"] + m["generated_tests"]:
            errors.append(f"{m['id']}: {len(hidden)} hidden tests, manifest says {m['official_tests'] + m['generated_tests']}")
        totals["problems"] += 1
        totals[m["split"]] += 1
        totals["hidden tests"] += len(hidden)
    print(", ".join(f"{k}: {v}" for k, v in totals.items()))
    for e in errors:
        print("ERROR", e)
    print("OK" if not errors else f"{len(errors)} problem(s) found")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
