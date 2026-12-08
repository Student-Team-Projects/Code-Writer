"""Build the benchmark problem set from the open-r1/codeforces dataset.

Picks Codeforces problems by rating, splits them into dev / test parts and writes:

    <out>/manifest.json                      problem list, split, source revision
    <out>/problems/<id>/problem_description.txt
    <out>/problems/<id>/problem.json         limits, rating, tags, URL
    <out>/problems/<id>/limits.json          time and memory limits in the solver's format
    <out>/problems/<id>/tests_public/{in,expected}/N   examples from the statement
    <out>/hidden/<id>/{in,expected}/N        official + generated tests (never shown to the system)

Only the problem data the system may see goes into problems/. Hidden tests live in a separate tree
so that the solver can be pointed at problems/ without any chance of reading them.

Usage:
    python scripts/build_dataset.py                 # 120 problems into ./benchmark
    python scripts/build_dataset.py --dry-run       # show the selection and download size only
"""

from __future__ import annotations

import argparse
import json
import random
import shutil
import sys
import tempfile
from collections import Counter, defaultdict
from pathlib import Path

import pyarrow.parquet as pq
from huggingface_hub import HfApi, hf_hub_download

REPO_ID = "open-r1/codeforces"
META_FILES = {
    "test": ["verifiable/test-00000-of-00001.parquet"],
}
BUCKET = 200  # rating bucket width

META_COLUMNS = [
    "id", "aliases", "contest_id", "contest_name", "contest_start_year", "index", "title",
    "time_limit", "memory_limit", "description", "input_format", "output_format",
    "interaction_format", "note", "examples", "rating", "tags", "official_tests",
    "official_tests_complete", "input_mode", "generated_checker", "executable", "generated_tests",
]


def log(msg: str) -> None:
    print(msg, file=sys.stderr, flush=True)


def normalize(text: str | None) -> str:
    """Unify line endings and make sure the text ends with a single newline."""
    if not text:
        return ""
    text = text.replace("\r\n", "\n").replace("\r", "\n")
    return text.rstrip("\n") + "\n"


def tex(text: str | None) -> str:
    """Codeforces wraps formulas in $$$...$$$; plain $...$ reads better for models and humans."""
    return (text or "").replace("$$$", "$").strip()


# --------------------------------------------------------------------------- selection

def load_candidates(revision: str, split: str, args) -> list[dict]:
    rows: list[dict] = []
    for name in META_FILES[split]:
        path = hf_hub_download(REPO_ID, name, repo_type="dataset", revision=revision)
        rows += pq.read_table(path, columns=META_COLUMNS).to_pylist()

    def eligible(r: dict) -> bool:
        return (
            r["rating"] is not None
            and args.min_rating <= r["rating"] <= args.max_rating
            and not r["interaction_format"]      # interactive problems
            and not r["generated_checker"]       # several correct answers
            and r["input_mode"] == "stdio"
            and r["executable"]
            # full official test set, or enough validated generated tests to stand in for it
            and (r["official_tests_complete"] or (r["generated_tests"] or 0) >= args.min_generated)
            and r["examples"]
        )

    return [r for r in rows if eligible(r)]


def bucket_of(rating: int) -> int:
    return rating // BUCKET * BUCKET


def quotas(available: Counter, n: int) -> dict[int, int]:
    """Spread n problems evenly over rating buckets; buckets that run short give their share away."""
    quota = {b: 0 for b in available}
    left = n
    while left > 0:
        open_buckets = [b for b in sorted(quota) if quota[b] < available[b]]
        if not open_buckets:
            break
        share = max(1, left // len(open_buckets))
        for b in open_buckets:
            take = min(share, available[b] - quota[b], left)
            quota[b] += take
            left -= take
            if left == 0:
                break
    return quota


def select(cands: list[dict], n: int, rng: random.Random) -> list[dict]:
    """Fill the rating quotas from as few contests as possible (each contest is one large download)."""
    by_contest: dict[str, list[dict]] = defaultdict(list)
    for r in cands:
        by_contest[r["contest_id"]].append(r)
    need = quotas(Counter(bucket_of(r["rating"]) for r in cands), n)

    chosen: list[dict] = []
    seen: set[str] = set()  # problem ids and their aliases (Div. 1 / Div. 2 copies of one problem)
    contests = list(by_contest)
    rng.shuffle(contests)  # random tie-breaking

    def gain(cid: str) -> int:
        free = dict(need)
        g = 0
        for r in by_contest[cid]:
            b = bucket_of(r["rating"])
            if free[b] > 0 and r["id"] not in seen:
                free[b] -= 1
                g += 1
        return g

    while sum(need.values()) > 0 and contests:
        best = max(contests, key=gain)
        if gain(best) == 0:
            break
        contests.remove(best)
        problems = by_contest[best][:]
        rng.shuffle(problems)
        for r in problems:
            b = bucket_of(r["rating"])
            if need[b] > 0 and r["id"] not in seen:
                need[b] -= 1
                chosen.append(r)
                seen.add(r["id"])
                seen.update(r["aliases"] or [])
    return chosen


def assign_splits(chosen: list[dict], dev_fraction: float, rng: random.Random) -> dict[str, str]:
    """Stratified by rating bucket, so dev and test have the same difficulty mix."""
    split: dict[str, str] = {}
    by_bucket: dict[int, list[dict]] = defaultdict(list)
    for r in chosen:
        by_bucket[bucket_of(r["rating"])].append(r)
    carry = 0.0
    for b in sorted(by_bucket):
        group = sorted(by_bucket[b], key=lambda r: r["id"])
        rng.shuffle(group)
        carry += len(group) * dev_fraction
        k = int(round(carry))
        carry -= k
        for i, r in enumerate(group):
            split[r["id"]] = "dev" if i < k else "test"
    return split


# --------------------------------------------------------------------------- writing

def folder_name(problem_id: str) -> str:
    return problem_id.replace("/", "")


def statement(r: dict) -> str:
    parts = [
        f"# {r['title']}",
        f"Time limit: {r['time_limit']:g} s. Memory limit: {r['memory_limit']:g} MB.",
        tex(r["description"]),
        "## Input",
        tex(r["input_format"]),
        "## Output",
        tex(r["output_format"]),
    ]
    for i, ex in enumerate(r["examples"], 1):
        parts += [f"## Example {i}", "Input:", "```", normalize(ex["input"]).rstrip("\n"), "```",
                  "Output:", "```", normalize(ex["output"]).rstrip("\n"), "```"]
    if r["note"]:
        parts += ["## Note", tex(r["note"])]
    return "\n\n".join(parts) + "\n"


def write_tests(root: Path, tests: list[tuple[str, str]]) -> None:
    (root / "in").mkdir(parents=True, exist_ok=True)
    (root / "expected").mkdir(parents=True, exist_ok=True)
    for i, (inp, out) in enumerate(tests, 1):
        (root / "in" / str(i)).write_text(normalize(inp), encoding="utf-8", newline="\n")
        (root / "expected" / str(i)).write_text(normalize(out), encoding="utf-8", newline="\n")


def limits_for(time_limit_s: float, memory_limit_mb: float) -> dict:
    """Limits in the solver's limits.json format: the official TL is the soft limit, runs are killed at 2x."""
    return {"time_soft": time_limit_s, "time_hard": 2 * time_limit_s, "memory": int(memory_limit_mb)}


def write_problem(out: Path, r: dict, split: str) -> None:
    d = out / "problems" / folder_name(r["id"])
    d.mkdir(parents=True, exist_ok=True)
    (d / "problem_description.txt").write_text(statement(r), encoding="utf-8", newline="\n")
    meta = {
        "id": r["id"],
        "title": r["title"],
        "url": f"https://codeforces.com/contest/{r['contest_id']}/problem/{r['index']}",
        "contest": r["contest_name"],
        "year": r["contest_start_year"],
        "rating": r["rating"],
        "tags": r["tags"],
        "time_limit_s": r["time_limit"],
        "memory_limit_mb": r["memory_limit"],
        "split": split,
    }
    (d / "problem.json").write_text(json.dumps(meta, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    (d / "limits.json").write_text(json.dumps(limits_for(r["time_limit"], r["memory_limit"])) + "\n", encoding="utf-8")
    write_tests(d / "tests_public", [(e["input"], e["output"]) for e in r["examples"]])


def generated_tests(revision: str, contest_id: str, ids: list[str], tmp: Path) -> dict[str, list[tuple[str, str]]]:
    name = f"generated_tests/test_cases_{contest_id}.parquet"
    path = hf_hub_download(REPO_ID, name, repo_type="dataset", revision=revision, local_dir=tmp)
    try:
        table = pq.read_table(path, columns=["problem_id", "test_i", "input", "output"],
                              filters=[("problem_id", "in", ids)])
        rows = sorted(table.to_pylist(), key=lambda t: (t["problem_id"], t["test_i"]))
    finally:
        Path(path).unlink(missing_ok=True)  # these files are 100-300 MB each; keep nothing
    result: dict[str, list[tuple[str, str]]] = defaultdict(list)
    for t in rows:
        result[t["problem_id"]].append((t["input"], t["output"]))
    return result


# --------------------------------------------------------------------------- main

def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", type=Path, default=Path("benchmark"))
    ap.add_argument("-n", type=int, default=120, help="number of problems (default 120)")
    ap.add_argument("--seed", type=int, default=2026)
    ap.add_argument("--dev-fraction", type=float, default=1 / 3, help="share of dev problems (default 1/3)")
    ap.add_argument("--min-rating", type=int, default=800)
    ap.add_argument("--max-rating", type=int, default=2400)
    ap.add_argument("--min-generated", type=int, default=10,
                    help="generated tests required when the official tests are truncated (default 10)")
    ap.add_argument("--split", choices=sorted(META_FILES), default="test",
                    help="source split; 'test' holds late-2024/2025 problems, least likely to be memorised")
    ap.add_argument("--revision", help="dataset commit to use (default: latest, recorded in the manifest)")
    ap.add_argument("--dry-run", action="store_true", help="print the selection and download size, write nothing")
    args = ap.parse_args()

    api = HfApi()
    revision = args.revision or api.dataset_info(REPO_ID).sha
    log(f"{REPO_ID} @ {revision}")

    rng = random.Random(args.seed)
    cands = load_candidates(revision, args.split, args)
    log(f"eligible problems: {len(cands)}")
    chosen = select(cands, args.n, rng)
    splits = assign_splits(chosen, args.dev_fraction, rng)
    contests = sorted({r["contest_id"] for r in chosen}, key=int)

    need_gen = sorted({r["contest_id"] for r in chosen if (r["generated_tests"] or 0) > 0}, key=int)
    sizes = {p.path: p.size for p in api.get_paths_info(
        REPO_ID, [f"generated_tests/test_cases_{c}.parquet" for c in need_gen],
        repo_type="dataset", revision=revision)}
    log(f"selected {len(chosen)} problems from {len(contests)} contests; "
        f"test download ~{sum(sizes.values()) / 1e9:.1f} GB (files are deleted after use)")
    log("by rating: " + ", ".join(f"{b}: {c}" for b, c in sorted(Counter(bucket_of(r['rating']) for r in chosen).items())))
    log("by split:  " + ", ".join(f"{s}: {c}" for s, c in sorted(Counter(splits.values()).items())))
    if args.dry_run:
        return

    out: Path = args.out
    for sub in ("problems", "hidden"):
        if (out / sub).exists():
            shutil.rmtree(out / sub)

    by_contest: dict[str, list[dict]] = defaultdict(list)
    for r in chosen:
        by_contest[r["contest_id"]].append(r)

    manifest_rows = []
    with tempfile.TemporaryDirectory(prefix="cw-dataset-") as tmp:
        for k, cid in enumerate(contests, 1):
            problems = by_contest[cid]
            log(f"[{k}/{len(contests)}] contest {cid}: {', '.join(r['index'] for r in problems)}")
            gen = generated_tests(revision, cid, [r["id"] for r in problems], Path(tmp)) if cid in need_gen else {}
            for r in problems:
                hidden = [(t["input"], t["output"]) for t in r["official_tests"]] + gen.get(r["id"], [])
                if not hidden:
                    log(f"  skip {r['id']}: no hidden tests")
                    continue
                write_problem(out, r, splits[r["id"]])
                write_tests(out / "hidden" / folder_name(r["id"]), hidden)
                manifest_rows.append({
                    "id": r["id"], "folder": folder_name(r["id"]), "split": splits[r["id"]],
                    "rating": r["rating"], "tags": r["tags"], "title": r["title"],
                    "official_tests": len(r["official_tests"]),
                    "official_tests_complete": r["official_tests_complete"],
                    "generated_tests": len(gen.get(r["id"], [])),
                })

    manifest_rows.sort(key=lambda m: (int(m["id"].split("/")[0]), m["id"]))
    manifest = {
        "source": REPO_ID,
        "revision": revision,
        "source_split": args.split,
        "seed": args.seed,
        "filters": {
            "rating": [args.min_rating, args.max_rating],
            "excluded": ["interactive", "multiple correct answers (has checker)", "file I/O", "not executable"],
        },
        "counts": dict(Counter(m["split"] for m in manifest_rows)),
        "problems": manifest_rows,
    }
    out.mkdir(parents=True, exist_ok=True)
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    log(f"done: {len(manifest_rows)} problems written to {out}")


if __name__ == "__main__":
    main()
