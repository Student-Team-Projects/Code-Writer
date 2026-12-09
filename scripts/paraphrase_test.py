"""Does the model solve a problem it cannot look up? Original vs rewritten statements.

    python scripts/paraphrase_test.py --model deepseek --samples 3

For each problem in benchmark-fresh/rewritten/<id>/ (a new story, new names and symbols, the same mathematics,
limits, input/output format and examples) the model writes --samples independent solutions from the original
statement and as many from the rewritten one, with the usual solve loop (at most --fixes fix requests). A
rewritten statement cannot be found on the internet, so if the model solves it as well as the original, it is
not copying. Accepted solutions are written to runs/paraphrase/submit/ for Codeforces (the hidden tests are not
public), with a verdicts CSV.

2279F accepts any optimal coloring, so its examples are checked with a small checker (same number of colors, same
piles, and inside every color no non-empty subset has XOR 0) instead of an exact comparison.
"""
import argparse
import json
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT / "src"), str(ROOT / "scripts")]

from CodeWriter.core.solver import Solver  # noqa: E402
from CodeWriter.utils.config_loader import Config  # noqa: E402
from CodeWriter.utils.exceptions import CompilationError, ExecutionError, SolverException  # noqa: E402
from run_benchmark import VISIBLE, solve  # noqa: E402

FRESH = ROOT / "benchmark-fresh"


def independent(values) -> bool:
    """No non-empty subset XORs to 0 <=> the numbers are linearly independent over GF(2)."""
    basis = []
    for v in values:
        for b in basis:
            v = min(v, v ^ b)
        if v == 0:
            return False
        basis.append(v)
    return True


def check_coloring(output: str, expected: str):
    """None if `output` is a valid optimal answer for every test of the 2279F example, else the reason."""
    out, exp = output.split(), expected.split()
    i = j = 0
    test = 0
    try:
        while j < len(exp):
            test += 1
            g = int(exp[j]); j += 1
            piles = []
            for _ in range(g):
                l = int(exp[j]); piles += exp[j + 1:j + 1 + l]; j += 1 + l
            k = int(out[i]); i += 1
            if k != g:
                return f"test {test}: {k} colors, but {g} is the minimum"
            got = []
            for c in range(k):
                l = int(out[i]); team = [int(x) for x in out[i + 1:i + 1 + l]]; i += 1 + l
                if not independent(team):
                    return f"test {test}: in color {c + 1} {team} some piles XOR to 0, so the opponent wins"
                got += team
            if sorted(got) != sorted(int(x) for x in piles):
                return f"test {test}: the colors do not contain exactly the piles {sorted(int(x) for x in piles)}"
        if i != len(out):
            return "extra output after the last test"
    except (IndexError, ValueError):
        return "output ended early or is not numbers"
    return None


def solve_with_checker(workdir: Path, model: dict, tag: str, attempts: int) -> dict:
    """The solve loop with check_coloring in place of the exact comparison (for 2279F)."""
    solver = Solver(str(workdir), model, cache_tag=tag)
    inp = (workdir / "tests_public" / "in" / "1").read_text()
    expected = (workdir / "tests_public" / "expected" / "1").read_text()
    for attempt in range(1, attempts + 1):
        try:
            solver.begin_chat() if attempt == 1 else solver.continue_chat()
        except SolverException as e:
            return {"accepted": False, "attempts": attempt, "api_error": str(e)[:200]}
        out_file, err_file = workdir / "out.txt", workdir / "err.txt"
        try:
            binary = solver.compiler.compile(solver.solution_path)
            solver.runner.run(binary, str(workdir / "tests_public" / "in" / "1"), str(out_file), str(err_file))
            problem = check_coloring(out_file.read_text(), expected)
        except CompilationError as e:
            problem = f"Compilation failed: {str(e)[:1500]}"
        except ExecutionError as e:
            problem = f"{e.kind}: {str(e)[:500]}"
        if problem is None:
            return {"accepted": True, "attempts": attempt, **{k: solver.client.usage[k] for k in ("input_tokens", "output_tokens")}}
        solver.last_error = {"failure_type": "Test Case Failure", "secret": False,
                             "error_details": f"{problem}\n---INPUT---\n{inp}\n---YOUR OUTPUT---\n"
                                              f"{out_file.read_text() if out_file.exists() else ''}"}
    return {"accepted": False, "attempts": attempts, **{k: solver.client.usage[k] for k in ("input_tokens", "output_tokens")}}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--model", default="deepseek")
    ap.add_argument("--samples", type=int, default=3)
    ap.add_argument("--fixes", type=int, default=2)
    ap.add_argument("--out", type=Path, default=ROOT / "runs" / "paraphrase")
    ap.add_argument("--problems", nargs="+", help="these problems, in this order (default: all rewritten ones)")
    args = ap.parse_args()

    model = Config.load(None).models(args.model)[0]
    model = dict(model, parameters=dict(model["parameters"], max_attempts=args.fixes + 1))
    results, submit = [], []
    names = args.problems or sorted(d.name for d in (FRESH / "rewritten").iterdir())
    for pid in names:
        rewritten = FRESH / "rewritten" / pid
        for kind, src in (("original", FRESH / "problems" / pid), ("rewritten", rewritten)):
            for i in range(1, args.samples + 1):
                d = args.out / pid / kind / f"sample-{i}"
                if d.exists():
                    shutil.rmtree(d)
                d.mkdir(parents=True)
                for name in VISIBLE:
                    s = src / name
                    if s.exists():
                        (shutil.copytree if s.is_dir() else shutil.copy)(s, d / name)
                print(f"== {pid} {kind} sample {i}", flush=True)
                r = (solve_with_checker(d, model, f"sample-{i}", args.fixes + 1) if pid == "2279F"
                     else solve(d, model, cache_tag=f"sample-{i}"))
                results.append({"problem": pid, "statement": kind, "sample": i, "accepted": r["accepted"],
                                "attempts": r["attempts"], "output_tokens": r.get("output_tokens", 0)})
                print(f"   accepted={r['accepted']} attempts={r['attempts']} output_tokens={r.get('output_tokens', 0)}",
                      flush=True)
                if r["accepted"] and not any(s[0] == pid and s[1] == kind for s in submit):
                    dst = args.out / "submit" / f"{pid}-{kind}.cpp"
                    dst.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy(d / "main.cpp", dst)
                    submit.append((pid, kind, dst.name))

    (args.out / "results.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    lines = ["problem,statement,file,url,verdict"]
    for pid, kind, name in submit:
        lines.append(f"{pid},{kind},{name},https://codeforces.com/contest/{pid[:4]}/problem/{pid[4:]},")
    (args.out / "submit" / "verdicts.csv").parent.mkdir(parents=True, exist_ok=True)
    (args.out / "submit" / "verdicts.csv").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\nproblem   statement  accepted samples")
    for pid in sorted({r["problem"] for r in results}):
        for kind in ("original", "rewritten"):
            rs = [r for r in results if r["problem"] == pid and r["statement"] == kind]
            print(f"{pid:8}  {kind:9}  {sum(r['accepted'] for r in rs)}/{len(rs)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
