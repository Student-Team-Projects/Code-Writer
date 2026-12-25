"""Mixed pool against a single-model pool, on the same problems, tests and brute force.

    python scripts/compare_pools.py --benchmark benchmark-fresh-hard --out runs/pools-hard13 --limit 3 --problems 2253F 2264F

Five samples per problem: main-1, main-2, main-3, second-1, third-1. They form three pools of three:
    DDD  main x3        DDG  main x2 + second        DGL  main + second + third
A vouch needs at least two solutions with the same answers. Each pool is judged with every check ("full") and
with one check off: "no-brute" (no brute force), "no-hard" (no worst-case inputs, only the 2 random max ones).
The helper programs, inputs and runs are made once per problem and shared, so pools differ only in their votes.
"A" is the baseline: main-1 is accepted if it passes the examples.

Writes rows.jsonl, summary.md and submit-pools/ (solutions to submit to Codeforces by hand). The same --out
continues an interrupted run. --limit is the most this run may spend on OpenRouter, --second-limit on Gemini
(samples and brute force together); requests that could go over are not sent (see core/budget.py).

After the submissions, fill in the "verdict" column of submit-pools/verdicts.csv and count the metrics (free):
    python scripts/compare_pools.py --out runs/pools-hard13 --verdicts
"""
import argparse
import csv
import json
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "src"))
sys.path.insert(0, str(ROOT / "scripts"))
from benchmark_verify import any_correct, cost, make_sample, summarize, write_submission_pack  # noqa: E402
from CodeWriter.core import budget  # noqa: E402
from CodeWriter.core.compiler import Compiler  # noqa: E402
from CodeWriter.utils.config_loader import Config  # noqa: E402
from CodeWriter.utils.exceptions import CompilationError  # noqa: E402
from CodeWriter.utils.logger import get_logger  # noqa: E402
from CodeWriter.verify.pipeline import Settings, Verifier  # noqa: E402

logger = get_logger("pools")
VARIANTS = {"full": {}, "no-brute": {"use_brute": False}, "no-hard": {"hard_max": 0}}


class HelperUnavailable(Exception):
    """A helper program was not written because the model could not be reached (no balance, for example)."""


class SharedVerifier(Verifier):
    """Helper programs and runs are remembered in `shared`, one dict per problem."""

    def __init__(self, *args, shared: dict, **kwargs):
        super().__init__(*args, **kwargs)
        self.shared = shared

    def _agent(self, role, model, task, check):
        if role not in self.shared["agents"]:
            binary = super()._agent(role, model, task, check)
            self.shared["agents"][role] = (binary, self.report.agents[role])
        binary, self.report.agents[role] = self.shared["agents"][role]
        problem = self.report.agents[role].get("last_problem") or ""
        if problem.startswith("API error"):  # a refusal caused by this would look like a result
            raise HelperUnavailable(f"{role}: {problem[:200]}")
        return binary

    def run_solution(self, binary, inp, name, runner, strict_time=False):
        key = (name, inp.parent.name, inp.name, strict_time)
        if key not in self.shared["runs"]:
            before = self.report.max_time.pop(name, None)
            out = super().run_solution(binary, inp, name, runner, strict_time)
            self.shared["runs"][key] = (out, self.report.max_time.pop(name, None))
            if before is not None:
                self.report.max_time[name] = before
        out, seconds = self.shared["runs"][key]
        if seconds is not None:
            self.report.max_time[name] = max(self.report.max_time.get(name, 0.0), seconds)
        return out

    def run_brute(self, brute, inp):
        key = ("brute", inp.parent.name, inp.name)
        if key not in self.shared["runs"]:
            self.shared["runs"][key] = super().run_brute(brute, inp)
        return self.shared["runs"][key]


def spent(what: str) -> str:
    return (f"SPENT {what}: OpenRouter ${sum(a['spent'] for a in budget._accounts.values()):.3f}, Gemini "
            f"${budget._gemini['spent']:.3f} this run, ${budget.gemini_spent():.3f} since the last top-up")


def apply_verdicts(out: Path) -> str:
    """Codeforces verdicts -> correctness of the chosen solutions and of the pools; rewrites rows.jsonl, summary.md."""
    with open(out / "submit-pools" / "verdicts.csv", encoding="utf-8", newline="") as f:
        verdict = {(r["problem"], r["sample"]): r["verdict"].strip().lower() in ("ok", "accepted", "ac")
                   for r in csv.DictReader(f) if r["verdict"].strip()}
    rows = [json.loads(x) for x in (out / "rows.jsonl").read_text(encoding="utf-8").splitlines()]
    for r in rows:
        if r["chosen"]:
            r["chosen_correct"] = verdict.get((r["problem"], r["chosen"]))
        r["pool_has_correct"] = any_correct([verdict.get((r["problem"], n)) for n in r["pool"]])
    (out / "rows.jsonl").write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8")
    summary = summarize(rows, list(dict.fromkeys(r["config"] for r in rows)))
    (out / "summary.md").write_text(summary, encoding="utf-8")
    return summary


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--main", default="ds17")
    ap.add_argument("--second", default="gemini")
    ap.add_argument("--third", default="glmflash")
    ap.add_argument("--brute", default="gemini", help="writes the brute force; the main model writes the other helpers")
    ap.add_argument("--benchmark", type=Path, default=ROOT / "benchmark-fresh-hard")
    ap.add_argument("--problems", nargs="+", help="default: all of the benchmark")
    ap.add_argument("--fixes", type=int, default=2)
    ap.add_argument("--workers", type=int, default=6, help="parallel requests to the main model")
    ap.add_argument("--limit", type=float, help="dollars this run may spend on OpenRouter; required for a run")
    ap.add_argument("--second-limit", type=float, default=2.0, help="dollars this run may spend on Gemini")
    ap.add_argument("--samples-only", action="store_true", help="make the samples, skip the verification")
    ap.add_argument("--verdicts", action="store_true", help="only count the metrics from submit-pools/verdicts.csv")
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args()
    if args.verdicts:
        print(apply_verdicts(args.out))
        return 0
    if args.limit is None:
        ap.error("--limit is required")
    budget.spend_limit = args.limit
    budget.gemini_limit = args.second_limit

    cfg = Config.load(None)
    models = {n: cfg.models(n)[0] for n in {args.main, args.second, args.third, args.brute}}
    m, g, t = args.main, args.second, args.third
    pools = {"DDD": [f"{m}-1", f"{m}-2", f"{m}-3"], "DDG": [f"{m}-1", f"{m}-2", f"{g}-1"],
             "DGL": [f"{m}-1", f"{g}-1", f"{t}-1"]}
    names = sorted({n for pool in pools.values() for n in pool})
    problems = all_problems = json.loads((args.benchmark / "manifest.json").read_text(encoding="utf-8"))["problems"]
    if args.problems:
        problems = [p for p in problems if p["folder"] in args.problems]

    # 1. Samples
    def sample(p, name):
        model_name, index = name.rsplit("-", 1)
        r = make_sample(args.benchmark / "problems" / p["folder"], args.out / p["folder"] / "pool" / name,
                        models[model_name], int(index), args.fixes)
        print(f"SAMPLE {p['folder']} {name} examples={'pass' if r['accepted'] else 'FAIL'} attempts={r.get('attempts')} "
              f"out={r.get('output_tokens')} {r.get('api_error') or ''}", flush=True)
        return r

    executors = {m: ThreadPoolExecutor(args.workers), g: ThreadPoolExecutor(3), t: ThreadPoolExecutor(8)}
    jobs = {(p["folder"], n): executors[n.rsplit("-", 1)[0]].submit(sample, p, n) for p in problems for n in names}
    samples = {}

    def when_ready():
        """Problems in the order their samples get finished."""
        waiting = list(problems)
        while waiting:
            ready = [p for p in waiting if all(jobs[p["folder"], n].done() for n in names)]
            if not ready:
                time.sleep(2)
                continue
            p = ready[0]
            waiting.remove(p)
            for n in names:
                key = (p["folder"], n)
                try:
                    samples[key] = jobs[key].result()
                except Exception as e:  # one broken sample must not stop the run
                    samples[key] = {"accepted": False, "api_error": str(e)[:300]}
                    print("SAMPLE", *key, "ERROR", str(e)[:300], flush=True)
            yield p

    if args.samples_only:
        list(when_ready())
        print(spent("samples"), flush=True)
        return 0

    # 2. Verdicts. Problems go one by one: parallel runs would distort the time measurements. Other samples may
    # still be on their way meanwhile; that is almost only waiting for the network
    rows_file = args.out / "rows.jsonl"
    rows = [json.loads(x) for x in rows_file.read_text(encoding="utf-8").splitlines()] if rows_file.is_file() else []
    for p in when_ready():
        folder = p["folder"]
        broken = [n for n in names if samples[folder, n].get("api_error")]
        if broken:
            print(f"SKIP {folder}: no answer from {broken}; run again to complete it", flush=True)
            continue
        if any(r["problem"] == p["id"] for r in rows):
            continue
        solutions = {}
        for n in names:
            src = args.out / folder / "pool" / n / "main.cpp"
            if src.is_file():
                try:
                    solutions[n] = Compiler().compile(str(src), flags=["-Wno-error"])
                except CompilationError:
                    pass
        first = f"{m}-1"
        usage = samples[folder, first]
        new = [{"problem": p["id"], "rating": p["rating"], "config": "A", "pool": [first],
                "verdict": "vouch" if first in solutions else "not sure", "chosen": first if first in solutions else None,
                "chosen_correct": None if first in solutions else False,
                "pool_has_correct": None if first in solutions else False,
                "tokens": usage["input_tokens"] + usage["output_tokens"], "cost": cost(models[m], usage), "reason": ""}]
        shared = {"agents": {}, "runs": {}}
        unavailable = None
        for variant, change in VARIANTS.items():
            for pool, members in pools.items():
                settings = Settings(**{"hard_max": 10, "max_test_all": True, "min_group": 2, **change})
                verifier = SharedVerifier(args.benchmark / "problems" / folder, args.out / folder / f"{pool}-{variant}",
                                          models[m], models[args.brute], settings, shared=shared)
                try:
                    rep = verifier.verify({n: solutions[n] for n in members if n in solutions})
                except HelperUnavailable as e:
                    unavailable = e
                    break
                used = [(models[n.rsplit("-", 1)[0]], samples[folder, n]) for n in members]
                used += [(models[args.brute] if role == "brute" else models[m], a) for role, a in rep.agents.items()]
                new.append({"problem": p["id"], "rating": p["rating"], "config": f"{pool}-{variant}", "pool": members,
                            "passed_examples": [n for n in members if n in solutions], "verdict": rep.verdict,
                            "reason": rep.reason, "chosen": rep.chosen, "chosen_correct": None if rep.chosen else False,
                            "pool_has_correct": None if any(n in solutions for n in members) else False,
                            "groups": rep.groups, "max_test": rep.max_test, "max_time": rep.max_time,
                            "tokens": sum(a.get("input_tokens", 0) + a.get("output_tokens", 0) for _, a in used),
                            "cost": sum(cost(model, a) for model, a in used)})
                print(f"VERDICT {folder} {pool}-{variant}: {rep.verdict} {rep.chosen or ''} | {rep.reason}", flush=True)
            if unavailable:
                break
        if unavailable:
            print(f"SKIP {folder}: {unavailable}; run again to complete it", flush=True)
            continue
        rows += new
        rows_file.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8")
    configs = ["A"] + [f"{pool}-{v}" for v in VARIANTS for pool in pools]
    summary = summarize(rows, configs)
    (args.out / "summary.md").write_text(summary, encoding="utf-8")
    write_submission_pack(args.out, "pools", rows, all_problems)  # rows may hold problems of earlier runs
    print(spent("total"))
    print(summary)
    return 0


if __name__ == "__main__":
    sys.exit(main())
