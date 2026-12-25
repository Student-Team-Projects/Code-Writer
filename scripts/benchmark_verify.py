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
# $ per 1M tokens (input, output); DeepSeek peak prices, off-peak is half. Unlisted models cost 0.
PRICES = {"deepseek-flash": (0.30, 1.20), "deepseek-v4-pro": (1.32, 3.96),
          "deepseek/deepseek-v4.1-flash-1017": (0.10, 0.30), "z-ai/glm-5.3-flash": (0.075, 0.25),
          "gemini-3.6-flash": (0.75, 3.75)}


def configs(main: str, second: str, strong: str = "-", third: str = "-", weak: str = "-") -> dict:
    m = [f"{main}-{i}" for i in range(1, 6)]
    c = m[:3] + [f"{second}-1", f"{second}-2"]
    c3 = m[:2] + [f"{second}-1", f"{second}-2", f"{third}-1"]
    e = [f"{strong}-{i}" for i in range(1, 6)]
    w = [f"{weak}-{i}" for i in range(1, 6)]
    return {
        "E": (e, Settings()),
        "C3": (c3, Settings(use_brute=False)),   # three model families, vote only
        "D3": (c3, Settings()),                  # C3 + brute force
        "W": (w, Settings()),                    # a weak model's pool with every check
        "W-vote": (w, Settings(use_brute=False)),
        "B": (m, Settings(use_brute=False)),
        "C": (c, Settings(use_brute=False)),
        "D": (c, Settings()),
        "D-noval": (c, Settings(use_validator=False)),
        "D-nomax": (c, Settings(use_max_test=False)),
        "B-brute": (m, Settings()),
        # Stricter time check: worst-case max inputs from a separate agent, every group member timed
        "B-hard": (m, Settings(hard_max=10, max_test_all=True)),
        "D-hard": (c, Settings(hard_max=10, max_test_all=True)),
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
    if not (sample_dir / "main.cpp").is_file():
        result = {"correct": False}
    elif not hidden.is_dir():
        result = {"correct": None, "hidden_failure": "no hidden tests: needs a Codeforces verdict"}
    else:
        result = score(sample_dir, hidden, model)
    done.write_text(json.dumps(result), encoding="utf-8")
    return result


def summarize(rows: list, names: list) -> str:
    """Correctness can be True, False or None (no hidden tests and no Codeforces verdict yet)."""
    def count(rs):
        good = sum(r["chosen_correct"] is True for r in rs)
        bad = sum(r["chosen_correct"] is False for r in rs)
        return good, bad, len(rs) - good - bad

    def cell(good, bad, unknown):
        known = good + bad
        text = f"{good}/{known} ({good / known:.0%})" if known else "-"
        return text + (f", {unknown} awaiting verdicts" if unknown else "")

    lines = ["| Config | Problems | Vouched | Correct of vouched (precision) | Coverage | False vouch | "
             "False refusal | Tokens/problem | Cost/problem |", "|---|---|---|---|---|---|---|---|---|"]
    for name in names:
        rs = [r for r in rows if r["config"] == name]
        if not rs:
            continue
        v = [r for r in rs if r["verdict"] == "vouch"]
        good, bad, unknown = count(v)
        refusal = sum(r["verdict"] != "vouch" and r["pool_has_correct"] is True for r in rs)
        n = len(rs)
        lines.append(f"| {name} | {n} | {len(v)} | {cell(good, bad, unknown)} | {len(v) / n:.0%} | {bad} | "
                     f"{refusal} | {sum(r['tokens'] for r in rs) // n:,} | ${sum(r['cost'] for r in rs) / n:.3f} |")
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
            good, bad, unknown = count(v)
            cells.append(f"{cell(good, bad, unknown)}, cov {len(v) / len(rs):.0%}" if v else "0 vouched")
        lines.append(f"| {name} | " + " | ".join(cells) + " |")
    lines += ["", "Precision target: 95%. False refusal: \"not sure\" although a pool solution is known to be correct."]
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
        names = r.get("pool") or ([f"{main_model['name']}-1"] if r["config"] == "A" else table[r["config"]][0])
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


def correct_of(scores: dict, folder: str, name: str):
    """True / False from the hidden tests or a recorded Codeforces verdict; None when unknown."""
    return scores.get((folder, name), {}).get("correct")


def any_correct(values):
    values = list(values)
    if any(v is True for v in values):
        return True
    return None if any(v is None for v in values) else False


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-c", "--config", help="config file (default: ./codewriter.json)")
    ap.add_argument("--main-model", default="deepseek", help="model of the main pool (A, B, C, D)")
    ap.add_argument("--second-model", default="gemini", help="second model for configurations C and D")
    ap.add_argument("--strong-model", default="deepseek", help="model of configuration E")
    ap.add_argument("--third-model", default="gptoss120", help="third model family for C3 and D3")
    ap.add_argument("--weak-model", default="flashlite", help="weak model for W and A-weak")
    ap.add_argument("--agent-model", help="model that writes the validator and generator (default: main)")
    ap.add_argument("--brute-model", help="model that writes the brute force (default: the agent model)")
    ap.add_argument("--slow-workers", type=int, default=1,
                    help="parallel requests to the third and weak models (Groq's free tier allows 8000 tokens/min)")
    ap.add_argument("--configs", nargs="+", default=["A", "B", "C", "D"])
    ap.add_argument("--split", choices=("dev", "test", "fresh"), default="dev")
    ap.add_argument("-n", type=int, default=20)
    ap.add_argument("--problems", nargs="+")
    ap.add_argument("--fixes", type=int, default=2, help="fix requests per pool sample (default 2)")
    ap.add_argument("--workers", type=int, default=6, help="parallel requests to the main model")
    ap.add_argument("--second-workers", type=int, default=1, help="parallel requests to the second model")
    ap.add_argument("--strong-workers", type=int, default=6, help="parallel requests to the strong model")
    ap.add_argument("--benchmark", type=Path, default=ROOT / "benchmark")
    ap.add_argument("--out", type=Path)
    ap.add_argument("--rescore", action="store_true",
                    help="no models, no verification: score every pool sample of --out again (after a change to "
                         "benchmark/invalid_tests.json) and recompute the rows and summary of these configurations")
    ap.add_argument("--verdicts", type=Path,
                    help="CSV of Codeforces verdicts (from the submission pack) for problems without hidden tests; "
                         "recomputes the rows and summary of these configurations, no models are called")
    args = ap.parse_args()

    try:
        cfg = Config.load(args.config)
        uses = set("".join(c[0] for c in args.configs))
        main_model = cfg.models(args.main_model)[0]
        second_model = cfg.models(args.second_model)[0] if uses & set("CD") else None
        strong_model = cfg.models(args.strong_model)[0] if "E" in uses else None
        third_model = cfg.models(args.third_model)[0] if any(c in ("C3", "D3") for c in args.configs) else None
        weak_model = cfg.models(args.weak_model)[0] if any(c.startswith("W") or c == "A-weak" for c in args.configs) else None
        agent_model = cfg.models(args.agent_model)[0] if args.agent_model else main_model
        brute_model = cfg.models(args.brute_model)[0] if args.brute_model else agent_model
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
    table = configs(main_model["name"], second_model["name"] if second_model else "-",
                    strong_model["name"] if strong_model else "-", third_model["name"] if third_model else "-",
                    weak_model["name"] if weak_model else "-")
    singles = {"A": main_model, "A-weak": weak_model}  # one solution, accepted if it passes the examples
    unknown = [c for c in args.configs if c not in singles and c not in table]
    if unknown:
        logger.error(f"❌ unknown configuration(s) {unknown}; known: A, {', '.join(table)}")
        return 2
    # Several runs can share one output folder (and its pools); each writes its own rows and summary
    run_name = "-".join(args.configs) + (f"-{len(problems)}p" if args.problems else "")
    rows_file = out / f"rows-{run_name}.jsonl"
    models = {m["name"]: m for m in (main_model, second_model, strong_model, third_model, weak_model) if m}
    logger.info(f"{len(problems)} problems, configurations {args.configs} → {out}")

    if args.rescore:
        return rescore(out, run_name, args, problems, table, main_model, second_model)
    if args.verdicts:
        return apply_verdicts(args.verdicts, rows_file, out, run_name, problems, table, main_model, args)

    # 1. Pools: every sample the chosen configurations need, in parallel, one thread pool per model
    needed = set()
    for c in args.configs:
        needed.update([f"{singles[c]['name']}-1"] if c in singles else table[c][0])
    workers = {main_model["name"]: args.workers}
    if second_model:
        workers[second_model["name"]] = args.second_workers
    if strong_model:
        workers.setdefault(strong_model["name"], args.strong_workers)
    for slow in (third_model, weak_model):
        if slow:
            workers.setdefault(slow["name"], args.slow_workers)
    executors = {name: ThreadPoolExecutor(w) for name, w in workers.items()}
    jobs = {}  # (folder, sample name) -> future
    for p in problems:
        pdir = args.benchmark / "problems" / p["folder"]
        for name in sorted(needed):
            model_name, index = name.rsplit("-", 1)
            jobs[p["folder"], name] = executors[model_name].submit(
                make_sample, pdir, out / p["folder"] / "pool" / name, models[model_name], int(index), args.fixes)
    samples = {}
    for key, future in jobs.items():
        try:
            samples[key] = future.result()
        except Exception as e:  # one broken sample must not stop the run
            logger.error(f"❌ sample {key}: {e}")
            samples[key] = {"accepted": False, "api_error": str(e)[:300]}
        if len(samples) % 10 == 0:
            logger.info(f"📦 samples ready: {len(samples)}/{len(jobs)}")
    for ex in executors.values():
        ex.shutdown()

    rows = []
    if rows_file.is_file():  # rows of a previous, interrupted run with the same configurations are kept
        rows = [json.loads(line) for line in rows_file.read_text(encoding="utf-8").splitlines() if line.strip()]
        logger.info(f"continuing: {len(rows)} rows already done")
    done_rows = {(r["problem"], r["config"]) for r in rows}
    for k, p in enumerate(problems, 1):
        folder = p["folder"]
        pool_dir = out / folder / "pool"
        hidden = args.benchmark / "hidden" / folder
        scores = {(folder, name): score_sample(pool_dir / name, hidden, main_model) for (f, name) in jobs if f == folder}
        sample_usage = {name: samples[folder, name] for (f, name) in jobs if f == folder}
        known = sorted(n for (f, n), s in scores.items() if s.get("correct"))
        logger.info(f"[{k}/{len(problems)}] {p['id']} (rating {p['rating']}): correct samples "
                    f"{known if hidden.is_dir() else 'unknown (no hidden tests)'}")

        def sample_cost(names):
            tokens = sum(sample_usage[n].get("input_tokens", 0) + sample_usage[n].get("output_tokens", 0) for n in names)
            dollars = sum(cost(models[n.rsplit("-", 1)[0]], sample_usage[n]) for n in names)
            return tokens, dollars

        for cname in args.configs:
            if (p["id"], cname) in done_rows:
                continue
            if cname in singles:
                first = f"{singles[cname]['name']}-1"
                tokens, dollars = sample_cost([first])
                accepted = sample_usage[first].get("accepted", False)
                rows.append({"problem": p["id"], "rating": p["rating"], "config": cname, "pool": [first],
                             "verdict": "vouch" if accepted else "not sure", "chosen": first if accepted else None,
                             "chosen_correct": correct_of(scores, folder, first) if accepted else False,
                             "pool_has_correct": correct_of(scores, folder, first), "tokens": tokens,
                             "cost": dollars, "reason": "passed the examples" if accepted else "failed the examples"})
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
            verifier = Verifier(args.benchmark / "problems" / folder, out / folder / cname, agent_model, brute_model,
                                settings)
            report = verifier.verify(solutions)
            agent_tokens = sum(a.get("input_tokens", 0) + a.get("output_tokens", 0) for a in report.agents.values())
            agent_cost = sum(cost(brute_model if role == "brute" else agent_model, a)
                             for role, a in report.agents.items())
            tokens, dollars = sample_cost(names)
            rows.append({"problem": p["id"], "rating": p["rating"], "config": cname, "pool": names, "verdict": report.verdict,
                         "reason": report.reason, "chosen": report.chosen,
                         # correctness of the chosen solution, also when only the threshold refused it (sweep)
                         "chosen_correct": correct_of(scores, folder, report.chosen) if report.chosen else False,
                         "pool_has_correct": any_correct(correct_of(scores, folder, n) for n in names),
                         "groups": report.groups, "share": report.share, "checks_passed": report.checks_passed,
                         "tokens": tokens + agent_tokens, "cost": dollars + agent_cost})
            logger.info(f"   {cname}: {report.verdict} — {report.reason}")
        with rows_file.open("w", encoding="utf-8") as f:
            f.writelines(json.dumps(r) + "\n" for r in rows)

    if any(r["verdict"] == "vouch" and r["chosen_correct"] is None for r in rows):
        pack = write_submission_pack(out, run_name, rows, problems)
        logger.info(f"📮 no hidden tests: submit the solutions listed in {pack} to Codeforces, fill in the "
                    f"verdicts, then run again with --verdicts {pack}")
    write_summary(out, run_name, rows, args, main_model, second_model, strong_model, agent_model, len(problems))
    return 0


def write_summary(out, run_name, rows, args, main_model, second_model, strong_model, agent_model, n):
    summary = (f"# Stage 2 run {out.name}\n\nMain model: {main_model['model']}, second: "
               f"{second_model['model'] if second_model else '-'}, strong (E): "
               f"{strong_model['model'] if strong_model else '-'}, agents: {agent_model['model']}; {n} "
               f"{args.split} problems, pool samples with at most {args.fixes} fixes. Costs at DeepSeek peak prices "
               f"(off-peak is half); free-tier models count as $0.\n\n" + summarize(rows, args.configs))
    (out / f"summary-{run_name}.md").write_text(summary, encoding="utf-8")
    print("\n" + summary)


def write_submission_pack(out: Path, run_name: str, rows: list, problems: list) -> Path:
    """One file per distinct vouched solution, and a CSV to fill in with Codeforces verdicts."""
    urls = {p["id"]: p.get("url", "") for p in problems}
    folders = {p["id"]: p["folder"] for p in problems}
    pack = out / f"submit-{run_name}"
    by_file = {}  # (problem, sample) -> configurations that vouched for it
    for r in rows:
        if r["verdict"] == "vouch" and r["chosen"]:
            by_file.setdefault((r["problem"], r["chosen"]), []).append(r["config"])
    old = {}
    csv_path = pack / "verdicts.csv"
    if csv_path.is_file():  # keep verdicts already filled in
        for line in csv_path.read_text(encoding="utf-8").splitlines()[1:]:
            parts = line.split(",")
            if len(parts) >= 5 and parts[4].strip():
                old[parts[0], parts[1]] = parts[4].strip()
    lines = ["problem,sample,file,url,verdict,configurations"]
    for (problem, sample), cfgs in sorted(by_file.items()):
        src = out / folders[problem] / "pool" / sample / "main.cpp"
        dst = pack / folders[problem] / f"{sample}.cpp"
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy(src, dst)
        lines.append(f"{problem},{sample},{dst.relative_to(pack)},{urls[problem]},{old.get((problem, sample), '')},"
                     f"{' '.join(cfgs)}")
    csv_path.parent.mkdir(parents=True, exist_ok=True)
    csv_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return csv_path


def apply_verdicts(csv_path: Path, rows_file: Path, out: Path, run_name: str, problems: list, table: dict,
                   main_model: dict, args) -> int:
    """Codeforces verdicts -> correctness of the vouched solutions. "OK" / "Accepted" counts as correct."""
    if not rows_file.is_file():
        logger.error(f"❌ {rows_file} not found: run these configurations first")
        return 2
    verdict = {}
    for line in csv_path.read_text(encoding="utf-8").splitlines()[1:]:
        parts = [x.strip() for x in line.split(",")]
        if len(parts) >= 5 and parts[4]:
            verdict[parts[0], parts[1]] = parts[4].lower() in ("ok", "accepted", "ac")
    rows = [json.loads(line) for line in rows_file.read_text(encoding="utf-8").splitlines() if line.strip()]
    for r in rows:
        if r["chosen"] and (r["problem"], r["chosen"]) in verdict:
            r["chosen_correct"] = verdict[r["problem"], r["chosen"]]
        names = r.get("pool") or ([f"{main_model['name']}-1"] if r["config"] == "A" else table[r["config"]][0])
        known = [verdict.get((r["problem"], n)) for n in names]
        r["pool_has_correct"] = any_correct(known)
    rows_file.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8")
    missing = sum(r["verdict"] == "vouch" and r["chosen_correct"] is None for r in rows)
    if missing:
        logger.warning(f"{missing} vouched solution(s) still have no verdict in {csv_path}")
    write_summary(out, run_name, rows, args, main_model, None, None, main_model, len(problems))
    return 0


if __name__ == "__main__":
    sys.exit(main())
