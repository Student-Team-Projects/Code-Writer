"""Hand-written constraint checks for benchmark problems whose hidden tests the agents' validators rejected.

Each check parses one input by the statement's input format and returns None if it is valid, else the first
broken constraint. They were written from the statements (benchmark/problems/<id>/problem_description.txt),
independently of the model-written validators, to confirm or refute those validators' findings.

    python scripts/constraint_checks.py                  # check every hidden test of these problems
    python scripts/constraint_checks.py --write          # also write benchmark/invalid_tests.json
"""
import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


class Bad(Exception):
    pass


def need(cond, why):
    if not cond:
        raise Bad(why)


class Tokens:
    def __init__(self, text):
        self.t = text.split()
        self.i = 0

    def next(self):
        need(self.i < len(self.t), "input ends too early")
        self.i += 1
        return self.t[self.i - 1]

    def int(self, lo, hi, name):
        v = int(self.next())
        need(lo <= v <= hi, f"{name}={v} outside [{lo}, {hi}]")
        return v

    def end(self):
        need(self.i == len(self.t), f"{len(self.t) - self.i} extra tokens")


def c2005C(tk):
    t = tk.int(1, 10**5, "t"); total = 0
    for _ in range(t):
        n = tk.int(1, 1000, "n"); m = tk.int(1, 1000, "m"); total += n * m
        for _ in range(n):
            s = tk.next(); need(len(s) == m and s.isalpha() and s.islower(), "bad string")
    need(total <= 10**6, f"sum of n*m = {total} > 1e6")


def c2009G2(tk):
    t = tk.int(1, 10**4, "t"); sn = sq = 0
    for _ in range(t):
        n = tk.int(1, 2 * 10**5, "n"); k = tk.int(1, n, "k"); q = tk.int(1, 2 * 10**5, "q"); sn += n; sq += q
        for _ in range(n):
            tk.int(1, n, "a_i")
        for _ in range(q):
            l = tk.int(1, n, "l"); r = tk.int(l, n, "r"); need(r >= l + k - 1, "r < l+k-1")
    need(sn <= 2 * 10**5, f"sum of n = {sn} > 2e5"); need(sq <= 2 * 10**5, f"sum of q = {sq} > 2e5")


def c2021C1(tk):
    t = tk.int(1, 10**4, "t"); sn = sm = 0
    for _ in range(t):
        n = tk.int(1, 2 * 10**5, "n"); m = tk.int(1, 2 * 10**5, "m"); tk.int(0, 0, "q"); sn += n; sm += m
        a = [tk.int(1, n, "a_i") for _ in range(n)]; need(len(set(a)) == n, "a is not a permutation")
        for _ in range(m):
            tk.int(1, n, "b_i")
    need(sn <= 2 * 10**5, f"sum of n = {sn} > 2e5"); need(sm <= 2 * 10**5, f"sum of m = {sm} > 2e5")


def c2028B(tk):
    t = tk.int(1, 10**5, "t")
    for _ in range(t):
        tk.int(1, 10**18, "n"); tk.int(0, 10**18, "b"); tk.int(0, 10**18, "c")


def c2030D(tk):
    t = tk.int(1, 10**4, "t"); sn = sq = 0
    for _ in range(t):
        n = tk.int(3, 2 * 10**5, "n"); q = tk.int(1, 2 * 10**5, "q"); sn += n; sq += q
        p = [tk.int(1, n, "p_i") for _ in range(n)]; need(len(set(p)) == n, "p is not a permutation")
        s = tk.next(); need(len(s) == n and set(s) <= {"L", "R"} and s[0] == "R" and s[-1] == "L", "bad s")
        for _ in range(q):
            tk.int(2, n - 1, "i")
    # "the sum of n and q over all test cases does not exceed 2e5": read as each sum separately, the lenient way
    need(sn <= 2 * 10**5, f"sum of n = {sn} > 2e5"); need(sq <= 2 * 10**5, f"sum of q = {sq} > 2e5")


def c2033G(tk):
    t = tk.int(1, 10**4, "t"); sn = sq = 0
    for _ in range(t):
        n = tk.int(2, 2 * 10**5, "n"); sn += n
        for _ in range(n - 1):
            tk.int(1, n, "u"); tk.int(1, n, "v")
        q = tk.int(1, 2 * 10**5, "q"); sq += q
        for _ in range(q):
            tk.int(1, n, "v_i"); tk.int(0, n, "k_i")
    need(sn <= 2 * 10**5, f"sum of n = {sn} > 2e5"); need(sq <= 2 * 10**5, f"sum of q = {sq} > 2e5")


def c2038A(tk):
    n = tk.int(1, 1000, "n"); tk.int(1, 10**6, "k")
    for _ in range(n):
        tk.int(1, 10**9, "a_i")
    for _ in range(n):
        tk.int(1, 1000, "b_i")


def c2044G2(tk):
    t = tk.int(1, 10**4, "t"); sn = 0
    for _ in range(t):
        n = tk.int(2, 2 * 10**5, "n"); sn += n
        for i in range(1, n + 1):
            need(tk.int(1, n, "r_i") != i, "r_i = i")
    need(sn <= 2 * 10**5, f"sum of n = {sn} > 2e5")


def c2050E(tk):
    t = tk.int(1, 10**3, "t"); sa = sb = 0
    for _ in range(t):
        a, b, c = tk.next(), tk.next(), tk.next(); sa += len(a); sb += len(b)
        need(1 <= len(a) <= 1000 and 1 <= len(b) <= 1000, "|a| or |b| out of range")
        need(len(c) == len(a) + len(b), f"|c| = {len(c)} != |a| + |b| = {len(a) + len(b)}")
    need(sa <= 2000 and sb <= 2000, f"sum |a| = {sa} or sum |b| = {sb} > 2000")


def c2051D(tk):
    t = tk.int(1, 10**4, "t"); sn = 0
    for _ in range(t):
        n = tk.int(3, 2 * 10**5, "n"); x = tk.int(1, 2 * 10**14, "x"); tk.int(x, 2 * 10**14, "y"); sn += n
        for _ in range(n):
            tk.int(1, 10**9, "a_i")
    need(sn <= 2 * 10**5, f"sum of n = {sn} > 2e5")


def c2060D(tk):
    t = tk.int(1, 10**4, "t"); sn = 0
    for _ in range(t):
        n = tk.int(2, 2 * 10**5, "n"); sn += n
        for _ in range(n):
            tk.int(1, 10**9, "a_i")
    need(sn <= 2 * 10**5, f"sum of n = {sn} > 2e5")


CHECKS = {name[1:]: f for name, f in globals().items() if name.startswith("c20") and callable(f)}


def check(problem: str, text: str):
    tk = Tokens(text)
    try:
        CHECKS[problem](tk)
        tk.end()
    except Bad as e:
        return str(e)
    except ValueError as e:
        return f"not a number: {e}"
    return None


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--benchmark", type=Path, default=ROOT / "benchmark")
    ap.add_argument("--write", action="store_true", help="write benchmark/invalid_tests.json")
    args = ap.parse_args()

    invalid = {}
    for problem in sorted(CHECKS):
        hidden = args.benchmark / "hidden" / problem / "in"
        if not hidden.is_dir():
            continue
        bad = {}
        tests = sorted(hidden.iterdir(), key=lambda p: int(p.name))
        for test in tests:
            why = check(problem, test.read_text(encoding="utf-8"))
            if why:
                bad[test.name] = why
        print(f"{problem:7} {len(bad):2}/{len(tests)} invalid" + (f": e.g. test {next(iter(bad))}: {next(iter(bad.values()))}" if bad else ""))
        if bad:
            invalid[problem] = {"tests": sorted(bad, key=int), "reasons": bad}
    # Examples must always pass: a check that rejects them is wrong
    for problem in sorted(CHECKS):
        public = args.benchmark / "problems" / problem / "tests_public" / "in"
        for test in sorted(public.iterdir()) if public.is_dir() else []:
            why = check(problem, test.read_text(encoding="utf-8"))
            if why:
                print(f"!! {problem}: the check rejects example {test.name} ({why}); fix the check")
                return 1
    if args.write:
        out = args.benchmark / "invalid_tests.json"
        note = ("Hidden tests that break their problem's constraints (found by scripts/audit_hidden_tests.py, "
                "confirmed by scripts/constraint_checks.py). Scoring skips them.")
        out.write_text(json.dumps({"_note": note, **invalid}, indent=2) + "\n", encoding="utf-8")
        print(f"wrote {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
