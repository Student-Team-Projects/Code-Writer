"""Stage 2 benchmark: what is the verifier's "vouch" worth? Configurations A-D of the plan on benchmark problems.

    python scripts/benchmark_verify.py                       # 20 dev problems, configurations A B C D
    python scripts/benchmark_verify.py --configs D D-noval D-nomax --out runs/stage2/x --resume

Per problem it generates one pool of solutions, reused by every configuration (replies are cached, so a
rerun costs nothing):
    main model (default "deepseek")   sample-1 .. sample-5
    second model (default "gemini")   sample-1 .. sample-2
Each sample is the current solve loop with at most --fixes fix requests; only samples that pass the examples
enter a pool. Every sample is also scored on the hidden tests, which only this script reads.

Configurations (same pool size, 5, for B-D):
    A        the current loop: vouch for main sample-1 if it passed the examples
    B        5 main-model samples, vote by behaviour (no brute force)
    C        3 main + 2 second-model samples, vote by behaviour (no brute force)
    D        C + the brute force as a trusted voice
    D-noval  D without the validator          D-nomax  D without the max-size time/memory test
    B-brute  B + the brute force (one model only)

Metrics per configuration: vouched, correct among vouched (precision), coverage, false vouches (vouched for
a wrong solution) and false refusals ("not sure" although the pool held a correct solution), tokens and
cost. The group-share threshold is swept over the dev problems; the verifier records everything needed.
Writes <out>/rows-<configs>.jsonl, <out>/summary-<configs>.md and a folder per problem; runs with other
configurations can reuse the same --out and its pools. Samples that failed with an API error (quota, outage)
are made again when the same --out is reused. Run it in Docker.
"""
import argparse
import json
import shutil
import sys
import threading
from concurrent.futures import ThreadPoolExecutor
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
from run_benchmark import pick, score, solve  # noqa: E402
from verify_problem import copy_visible  # noqa: E402

logger = get_logger("stage2")
THRESHOLDS = (0.2, 0.4, 0.5, 0.6, 0.8, 1.0)
# $ per 1M tokens (input, output); DeepSeek peak prices, off-peak is half. Free-tier models cost 0.
PRICES = {"deepseek-flash": (0.30, 1.20), "deepseek-v4-pro": (1.32, 3.96)}


def configs(main: str, second: str) -> dict:
    m = [f"{main}-{i}" for i in range(1, 6)]
    c = m[:3] + [f"{second}-1", f"{second}-2"]
    return {
        "B": (m, Settings(use_brute=False)),
        "C": (c, Settings(use_brute=False)),
        "D": (c, Settings()),
        "D-noval": (c, Settings(use_validator=False)),
        "D-nomax": (c, Settings(use_max_test=False)),
        "B-brute": (m, Settings()),
    }


def cost(model: dict, usage: dict) -> float:
    price_in, price_out = PRICES.get(model["model"], (0.0, 0.0))
    return (usage.get("input_tokens", 0) * price_in + usage.get("output_tokens", 0) * price_out) / 1e6


def make_sample(problem_dir: Path, sample_dir: Path, model: dict, index: int, fixes: int) -> dict:
    done = sample_dir / "result.json"
    if done.is_file():
        result = json.loads(done.read_text(encoding="utf-8"))
        if not result.get("api_error"):  # samples cut short by the API (quota, outage) are made again
            return result
    if sample_dir.exists():  # left half-made by an interrupted run, or an API failure: start clean
        shutil.rmtree(sample_dir)
    copy_visible(problem_dir, sample_dir)
    limited = dict(model, parameters=dict(model["parameters"], max_attempts=fixes + 1))
    result = solve(sample_dir, limited, cache_tag=f"sample-{index}")
    if not result["accepted"]:
        (sample_dir / "main.cpp").unlink(missing_ok=True)  # failed the examples: never enters a pool
    done.write_text(json.dumps(result), encoding="utf-8")
    return result


def score_sample(sample_dir: Path, hidden: Path, model: dict) -> dict:
    done = sample_dir / "score.json"
    if done.is_file():
        return json.loads(done.read_text(encoding="utf-8"))
    result = score(sample_dir, hidden, model) if (sample_dir / "main.cpp").is_file() else {"correct": False}
    done.write_text(json.dumps(result), encoding="utf-8")
    return result


def summarize(rows: list, names: list) -> str:
    lines = ["| Config | Problems | Vouched | Correct of vouched | Precision | Coverage | False vouch | "
             "False refusal | Tokens/problem | Cost/problem |", "|---|---|---|---|---|---|---|---|---|---|"]
    for name in names:
        rs = [r for r in rows if r["config"] == name]
        if not rs:
            continue
        v = [r for r in rs if r["verdict"] == "vouch"]
        ok = sum(r["chosen_correct"] for r in v)
        refusal = sum(r["verdict"] != "vouch" and r["pool_has_correct"] for r in rs)
        n = len(rs)
        lines.append(f"| {name} | {n} | {len(v)} | {ok} | {ok / len(v):.0%} | {len(v) / n:.0%} | {len(v) - ok} | "
                     f"{refusal} | {sum(r['tokens'] for r in rs) // n:,} | ${sum(r['cost'] for r in rs) / n:.3f} |"
                     if v else
                     f"| {name} | {n} | 0 | 0 | - | 0% | 0 | {refusal} | {sum(r['tokens'] for r in rs) // n:,} | "
                     f"${sum(r['cost'] for r in rs) / n:.3f} |")
    lines += ["", "Threshold sweep (share of the pool the largest group needs; other checks unchanged):", "",
              "| Config | " + " | ".join(f"t={t:g}" for t in THRESHOLDS) + " |",
              "|---|" + "---|" * len(THRESHOLDS)]
    for name in names:
        rs = [r for r in rows if r["config"] == name and "share" in r]
        if not rs:
            continue
        cells = []
        for t in THRESHOLDS:
            v = [r for r in rs if r["checks_passed"] and r["share"] >= t - 1e-9]
            ok = sum(r["chosen_correct"] for r in v)
            cells.append(f"{ok}/{len(v)} ({len(v) / len(rs):.0%} cov)" if v else "0/0")
        lines.append(f"| {name} | " + " | ".join(cells) + " |")
    lines += ["", "Cells of the sweep: correct vouches / vouches (coverage). Precision target: 95%."]
    return "\n".join(lines) + "\n"


def rescore(out: Path, run_name: str, args, problems: list, table: dict, main_model: dict,
            second_model) -> int:
    rows_file = out / f"rows-{run_name}.jsonl"
    if not rows_file.is_file():
        logger.error(f"❌ {rows_file} not found: run these configurations first")
        return 2
    rows = [json.loads(line) for line in rows_file.read_text(encoding="utf-8").splitlines() if line.strip()]
    folders = {p["id"]: p["folder"] for p in problems}
    scores = {}
    for folder in sorted(set(folders.values())):
        for sample in sorted((out / folder / "pool").iterdir()):
            (sample / "score.json").unlink(missing_ok=True)
            scores[folder, sample.name] = score_sample(sample, args.benchmark / "hidden" / folder, main_model)
        logger.info(f"rescored {folder}: correct {sorted(n for (f, n), s in scores.items() if f == folder and s['correct'])}")
    for r in rows:
        folder = folders[r["problem"]]
        names = [f"{main_model['name']}-1"] if r["config"] == "A" else table[r["config"]][0]
        r["chosen_correct"] = bool(r["chosen"]) and scores[folder, r["chosen"]]["correct"]
        r["pool_has_correct"] = any(scores.get((folder, n), {}).get("correct", False) for n in names)
    rows_file.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8")
    summary = (f"# Stage 2 run {out.name} (rescored without invalid hidden tests)\n\nMain model: "
               f"{main_model['model']}, second model: {second_model['model'] if second_model else '-'}, "
               f"{len(problems)} {args.split} problems. Costs at DeepSeek peak prices (off-peak is half).\n\n"
               + summarize(rows, args.configs))
    (out / f"summary-{run_name}.md").write_text(summary, encoding="utf-8")
    print("\n" + summary)
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-c", "--config", help="config file (default: ./codewriter.json)")
    ap.add_argument("--main-model", default="deepseek", help="model name in the config for the main pool and agents")
    ap.add_argument("--second-model", default="gemini", help="second model for configurations C and D")
    ap.add_argument("--configs", nargs="+", default=["A", "B", "C", "D"])
    ap.add_argument("--split", choices=("dev", "test"), default="dev")
    ap.add_argument("-n", type=int, default=20)
    ap.add_argument("--problems", nargs="+")
    ap.add_argument("--fixes", type=int, default=2, help="fix requests per pool sample (default 2)")
    ap.add_argument("--workers", type=int, default=6, help="parallel requests to the main model")
    ap.add_argument("--second-workers", type=int, default=1, help="parallel requests to the second model")
    ap.add_argument("--benchmark", type=Path, default=ROOT / "benchmark")
    ap.add_argument("--out", type=Path)
    ap.add_argument("--rescore", action="store_true",
                    help="no models, no verification: score every pool sample of --out again (after a change to "
                         "benchmark/invalid_tests.json) and recompute the rows and summary of these configurations")
    args = ap.parse_args()

    try:
        cfg = Config.load(args.config)
        main_model = cfg.models(args.main_model)[0]
        needs_second = any(c[0] in "CD" for c in args.configs)
        second_model = cfg.models(args.second_model)[0] if needs_second else None
    except ConfigurationException as e:
        logger.error(f"❌ {e}")
        return 2

    manifest = json.loads((args.benchmark / "manifest.json").read_text(encoding="utf-8"))
    if args.problems:
        wanted = {p.replace("/", "") for p in args.problems}
        problems = [p for p in manifest["problems"] if p["folder"] in wanted]
    else:
        problems = pick(manifest, args.split, args.n)
    out = args.out or ROOT / "runs" / "stage2" / datetime.now().strftime("%Y%m%d-%H%M%S")
    out.mkdir(parents=True, exist_ok=True)
    table = configs(main_model["name"], second_model["name"] if second_model else "-")
    unknown = [c for c in args.configs if c != "A" and c not in table]
    if unknown:
        logger.error(f"❌ unknown configuration(s) {unknown}; known: A, {', '.join(table)}")
        return 2
    # Several runs can share one output folder (and its pools); each writes its own rows and summary
    run_name = "-".join(args.configs) + (f"-{len(problems)}p" if args.problems else "")
    logger.info(f"{len(problems)} problems, configurations {args.configs} → {out}")

    if args.rescore:
        return rescore(out, run_name, args, problems, table, main_model, second_model)

    # 1. Pools: every sample every configuration might need, in parallel per model
    jobs = {}  # (folder, sample name) -> future
    lock = threading.Lock()
    with ThreadPoolExecutor(args.workers) as main_pool, ThreadPoolExecutor(args.second_workers) as second_pool:
        for p in problems:
            pdir = args.benchmark / "problems" / p["folder"]
            for i in range(1, 6):
                name = f"{main_model['name']}-{i}"
                jobs[p["folder"], name] = main_pool.submit(make_sample, pdir, out / p["folder"] / "pool" / name,
                                                           main_model, i, args.fixes)
            if second_model:
                for i in (1, 2):
                    name = f"{second_model['name']}-{i}"
                    jobs[p["folder"], name] = second_pool.submit(make_sample, pdir, out / p["folder"] / "pool" / name,
                                                                 second_model, i, args.fixes)
        samples = {}
        for key, future in jobs.items():
            try:
                samples[key] = future.result()
            except Exception as e:  # one broken sample must not stop the run
                logger.error(f"❌ sample {key}: {e}")
                samples[key] = {"accepted": False, "api_error": str(e)[:300]}
            with lock:
                done = len(samples)
            if done % 10 == 0:
                logger.info(f"📦 samples ready: {done}/{len(jobs)}")

    rows_file = out / f"rows-{run_name}.jsonl"
    rows = []
    if rows_file.is_file():  # rows of a previous, interrupted run with the same configurations are kept
        rows = [json.loads(line) for line in rows_file.read_text(encoding="utf-8").splitlines() if line.strip()]
        logger.info(f"continuing: {len(rows)} rows already done")
    done_rows = {(r["problem"], r["config"]) for r in rows}
    for k, p in enumerate(problems, 1):
        folder = p["folder"]
        pool_dir = out / folder / "pool"
        hidden = args.benchmark / "hidden" / folder
        models = {main_model["name"]: main_model, **({second_model["name"]: second_model} if second_model else {})}
        scores = {name: score_sample(pool_dir / name, hidden, main_model) for (f, name) in jobs if f == folder}
        sample_usage = {name: samples[folder, name] for (f, name) in jobs if f == folder}
        logger.info(f"[{k}/{len(problems)}] {p['id']} (rating {p['rating']}): correct samples "
                    f"{sorted(n for n, s in scores.items() if s['correct'])}")

        def sample_cost(names):
            tokens = sum(sample_usage[n].get("input_tokens", 0) + sample_usage[n].get("output_tokens", 0) for n in names)
            dollars = sum(cost(models[n.rsplit("-", 1)[0]], sample_usage[n]) for n in names)
            return tokens, dollars

        for cname in args.configs:
            if (p["id"], cname) in done_rows:
                continue
            if cname == "A":
                first = f"{main_model['name']}-1"
                tokens, dollars = sample_cost([first])
                accepted = sample_usage[first].get("accepted", False)
                rows.append({"problem": p["id"], "rating": p["rating"], "config": "A",
                             "verdict": "vouch" if accepted else "not sure", "chosen": first if accepted else None,
                             "chosen_correct": bool(accepted and scores[first]["correct"]),
                             "pool_has_correct": scores[first]["correct"], "tokens": tokens, "cost": dollars,
                             "reason": "passed the examples" if accepted else "failed the examples"})
                continue
            names, settings = table[cname]
            solutions = {}
            for n in names:
                src = pool_dir / n / "main.cpp"
                if src.is_file():
                    try:
                        solutions[n] = Compiler().compile(str(src), flags=["-Wno-error"])
                    except CompilationError:
                        pass
            verifier = Verifier(args.benchmark / "problems" / folder, out / folder / cname, main_model, main_model,
                                settings)
            report = verifier.verify(solutions)
            agent_tokens = sum(a.get("input_tokens", 0) + a.get("output_tokens", 0) for a in report.agents.values())
            agent_cost = sum(cost(main_model, a) for a in report.agents.values())
            tokens, dollars = sample_cost(names)
            rows.append({"problem": p["id"], "rating": p["rating"], "config": cname, "verdict": report.verdict,
                         "reason": report.reason, "chosen": report.chosen,
                         # correctness of the chosen solution, also when only the threshold refused it (sweep)
                         "chosen_correct": bool(report.chosen) and scores[report.chosen]["correct"],
                         "pool_has_correct": any(scores[n]["correct"] for n in names),
                         "groups": report.groups, "share": report.share, "checks_passed": report.checks_passed,
                         "tokens": tokens + agent_tokens, "cost": dollars + agent_cost})
            logger.info(f"   {cname}: {report.verdict} — {report.reason}")
        with rows_file.open("w", encoding="utf-8") as f:
            f.writelines(json.dumps(r) + "\n" for r in rows)

    summary = (f"# Stage 2 run {out.name}\n\nMain model: {main_model['model']}, second model: "
               f"{second_model['model'] if second_model else '-'}, {len(problems)} {args.split} problems, "
               f"pool samples with at most {args.fixes} fixes. Costs at DeepSeek peak prices (off-peak is half); "
               f"free-tier models count as $0.\n\n" + summarize(rows, args.configs))
    (out / f"summary-{run_name}.md").write_text(summary, encoding="utf-8")
    print("\n" + summary)
    return 0


if __name__ == "__main__":
    sys.exit(main())
