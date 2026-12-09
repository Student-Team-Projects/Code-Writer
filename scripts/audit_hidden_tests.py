"""Find hidden tests that break the problem's own constraints.

    python scripts/audit_hidden_tests.py runs/stage2/dev20            # report only
    python scripts/audit_hidden_tests.py runs/stage2/dev20 --json audit.json

The generated tests of open-r1/codeforces were checked against human solutions, not against the constraints
of the statement, and some break them (for example 2021C1: the sum of n over test cases reaches 1.3 million
where the statement allows 200 000). A correct solution may then time out on a test that can never occur.

This runs the validator the verifier's agent wrote for each problem of a run (<run>/<problem>/*/agents/
validator) on every hidden test and lists the tests it rejects, with its reason. A model-written validator
can itself be wrong, so every finding must be checked against the statement before a test is excluded in
benchmark/invalid_tests.json. Run it in Docker (the validators are Linux binaries).
"""
import argparse
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("run", type=Path, help="a benchmark_verify.py output folder")
    ap.add_argument("--benchmark", type=Path, default=ROOT / "benchmark")
    ap.add_argument("--json", type=Path, help="write the findings here")
    ap.add_argument("--timeout", type=float, default=60.0)
    args = ap.parse_args()

    findings = {}
    for problem in sorted(p for p in args.run.iterdir() if p.is_dir()):
        validators = sorted(problem.glob("*/agents/validator"))
        hidden = args.benchmark / "hidden" / problem.name / "in"
        if not validators or not hidden.is_dir():
            continue
        validator = validators[0]
        rejected = {}
        tests = sorted(hidden.iterdir(), key=lambda p: int(p.name) if p.name.isdigit() else p.name)
        for test in tests:
            try:
                with test.open("rb") as f:
                    r = subprocess.run([str(validator)], stdin=f, capture_output=True, timeout=args.timeout)
                ok, why = r.returncode == 0, r.stderr.decode(errors="replace").strip()[:200]
            except subprocess.TimeoutExpired:
                ok, why = False, "validator timed out"
            if not ok:
                rejected[test.name] = why
        findings[problem.name] = {"validator": str(validator.relative_to(args.run)), "tests": len(tests),
                                  "rejected": rejected}
        flag = f"{len(rejected)}/{len(tests)} rejected" if rejected else "all valid"
        print(f"{problem.name:8} {flag}" + (f": e.g. test {next(iter(rejected))}: {next(iter(rejected.values()))}"
                                             if rejected else ""))
    if args.json:
        args.json.write_text(json.dumps(findings, indent=2), encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main())
