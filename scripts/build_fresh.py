"""Build a set of FRESH Codeforces problems, newer than the models' training data.

    python scripts/build_fresh.py                                   # defaults below
    python scripts/build_fresh.py --after 2026-10-18 --buckets 1700-2000:5 2100-2400:5 2500-2900:5

Problems from the main benchmark (late 2024 - early 2025) are almost certainly in the training data of
current models, which then solve even 2400-rated ones on the first try. This picks problems from contests that
started after --after, through the Codeforces API, and downloads their statements.

Excluded: interactive problems, problems without a rating yet (Codeforces rates them a few weeks after the
contest), problems whose statement allows several correct answers (we compare outputs exactly), duplicates of
the same problem in parallel Div. 1 / Div. 2 rounds, and file input/output.

Codeforces publishes no full tests, only the examples. Whether a solution is correct is decided by submitting it
(see benchmark_verify.py --submission-pack). Writes:
    <out>/manifest.json                                   problem list (committed)
    <out>/problems/<id>/problem_description.txt, problem.json, limits.json, tests_public/   (not committed)
"""
import argparse
import json
import random
import re
import sys
import time
import urllib.request
from datetime import datetime, timezone
from pathlib import Path

from bs4 import BeautifulSoup, NavigableString

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
from build_dataset import limits_for, write_tests  # noqa: E402

API = "https://codeforces.com/api/"
USER_AGENT = "code-writer-benchmark (student project)"
# Statements that accept several answers need a checker, which we do not have
MANY_ANSWERS = re.compile(r"multiple (possible |correct |valid )?(answers|solutions)|print any|output any|any of them|"
                          r"any such|any one of them|any valid|any correct", re.IGNORECASE)


def log(msg: str) -> None:
    print(msg, file=sys.stderr, flush=True)


def fetch(url: str) -> str:
    time.sleep(2.0)  # Codeforces asks API users for at most one request per 2 seconds; pages get the same
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(req, timeout=60) as r:
        return r.read().decode("utf-8")


def api(method: str) -> dict:
    data = json.loads(fetch(API + method))
    if data.get("status") != "OK":
        raise RuntimeError(f"Codeforces API {method}: {data.get('comment')}")
    return data["result"]


# ------------------------------------------------------------------ statement HTML -> our text format

def text_of(node) -> str:
    """Readable text of a statement section: paragraphs and list items on their own lines, $$$ -> $."""
    parts = []

    def walk(n):
        if isinstance(n, NavigableString):
            parts.append(str(n))
            return
        if n.name == "li":
            parts.append("\n- ")
        if n.name in ("p", "div", "ul", "ol", "center", "pre"):
            parts.append("\n\n")
        if n.name == "br":
            parts.append("\n")
        for child in n.children:
            walk(child)
        if n.name in ("p", "div", "ul", "ol", "center"):
            parts.append("\n\n")

    walk(node)
    text = "".join(parts).replace("$$$", "$").replace(" ", " ")
    text = re.sub(r"[ \t]+\n", "\n", text)
    text = re.sub(r"\n{3,}", "\n\n", text)
    return text.strip()


def sample_text(pre) -> str:
    lines = pre.select(".test-example-line")
    if lines:
        return "\n".join(line.get_text() for line in lines) + "\n"
    for br in pre.find_all("br"):
        br.replace_with("\n")
    return pre.get_text().strip("\n") + "\n"


def parse_statement(html: str) -> dict:
    soup = BeautifulSoup(html, "html.parser")
    st = soup.select_one(".problem-statement")
    if st is None:
        raise ValueError("no problem statement on the page")
    header = st.select_one(".header")

    def prop(cls):
        el = header.select_one(cls)
        el.select_one(".property-title").extract()
        return el.get_text(" ", strip=True)

    title = header.select_one(".title").get_text(strip=True)
    time_limit = float(re.search(r"([\d.]+)\s*second", prop(".time-limit")).group(1))
    memory = int(re.search(r"(\d+)\s*megabyte", prop(".memory-limit")).group(1))
    io = (prop(".input-file"), prop(".output-file"))
    legend = header.find_next_sibling("div")
    sections = {}
    for name in ("input-specification", "output-specification", "note"):
        el = st.select_one("." + name)
        if el is not None:
            t = el.select_one(".section-title")
            if t:
                t.extract()
            sections[name] = text_of(el)
    examples = [(sample_text(s.select_one(".input pre")), sample_text(s.select_one(".output pre")))
                for s in st.select(".sample-test")]
    # Several examples are sometimes packed in one block as separate inputs/outputs
    if len(examples) == 1:
        ins, outs = st.select(".sample-test .input pre"), st.select(".sample-test .output pre")
        if len(ins) > 1 and len(ins) == len(outs):
            examples = [(sample_text(i), sample_text(o)) for i, o in zip(ins, outs)]
    return {"title": re.sub(r"^[A-Z]\d*\.\s*", "", title), "time_limit": time_limit, "memory_limit": memory,
            "io": io, "legend": text_of(legend) if legend else "", "input": sections.get("input-specification", ""),
            "output": sections.get("output-specification", ""), "note": sections.get("note", ""),
            "examples": examples}


def statement_text(s: dict) -> str:
    parts = [f"# {s['title']}", f"Time limit: {s['time_limit']:g} s. Memory limit: {s['memory_limit']} MB.",
             s["legend"], "## Input", s["input"], "## Output", s["output"]]
    for i, (inp, out) in enumerate(s["examples"], 1):
        parts += [f"## Example {i}", "Input:", "```", inp.rstrip("\n"), "```", "Output:", "```", out.rstrip("\n"), "```"]
    if s["note"]:
        parts += ["## Note", s["note"]]
    return "\n\n".join(parts) + "\n"


# ------------------------------------------------------------------ main

def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--after", default="2026-10-18",
                    help="only contests that started on or after this date (default 2026-10-18: after the "
                         "release of deepseek-flash, DeepSeek-V4.1-Flash-1017)")
    ap.add_argument("--buckets", nargs="+", default=["1700-2000:5", "2100-2400:5", "2500-2900:5"],
                    help="rating ranges and how many problems from each, as LOW-HIGH:COUNT")
    ap.add_argument("--seed", type=int, default=2026)
    ap.add_argument("--out", type=Path, default=ROOT / "benchmark-fresh")
    ap.add_argument("--skip", nargs="*", default=[],
                    help="problem ids to pass over by hand, e.g. multi-phase problems the tester can't check")
    ap.add_argument("--exclude", nargs="*", type=Path, default=[],
                    help="manifests or problem folders whose problems must not be picked again")
    ap.add_argument("--ids", nargs="+", default=[],
                    help="take exactly these problems (e.g. 2287D), rated or not, instead of --buckets")
    args = ap.parse_args()

    after = datetime.strptime(args.after, "%Y-%m-%d").replace(tzinfo=timezone.utc).timestamp()
    contests = {c["id"]: c for c in api("contest.list?gym=false")
                if c["phase"] == "FINISHED" and c.get("startTimeSeconds", 0) >= after}
    problems = [p for p in api("problemset.problems")["problems"]
                if p.get("contestId") in contests and "interactive" not in p.get("tags", [])
                and (f"{p['contestId']}{p['index']}" in args.ids if args.ids else "rating" in p)]
    log(f"{len(contests)} contests since {args.after}, {len(problems)} non-interactive problems to choose from")

    # The same problem appears in parallel Div. 1 and Div. 2 rounds under different ids: keep one
    seen, unique = set(), []
    for p in sorted(problems, key=lambda p: (p["contestId"], p["index"])):
        if p["name"] not in seen:
            seen.add(p["name"])
            unique.append(p)

    used = set()
    for path in args.exclude:
        if path.is_file():
            used |= {r["folder"] for r in json.loads(path.read_text(encoding="utf-8"))["problems"]}
        elif path.is_dir():
            used |= {d.name for d in path.iterdir() if d.is_dir()}
    unique = [p for p in unique if f"{p['contestId']}{p['index']}" not in used]

    rng = random.Random(args.seed)
    chosen, skipped = [], []
    for spec in [f"0-9999:{len(args.ids)}"] if args.ids else args.buckets:
        rng_part, count = spec.split(":")
        lo, hi = map(int, rng_part.split("-"))
        pool = [p for p in unique if lo <= p.get("rating", 0) <= hi]
        rng.shuffle(pool)
        taken = 0
        for p in pool:
            if taken == int(count):
                break
            pid = f"{p['contestId']}{p['index']}"
            if pid in args.skip:
                skipped.append((pid, "skipped by hand"))
                continue
            url = f"https://codeforces.com/contest/{p['contestId']}/problem/{p['index']}"
            try:
                s = parse_statement(fetch(url))
            except Exception as e:  # odd page layout: skip rather than guess
                skipped.append((pid, f"could not parse: {e}"))
                continue
            whole = " ".join([s["legend"], s["output"], s["note"]])
            if MANY_ANSWERS.search(whole):
                skipped.append((pid, f"several correct answers ({MANY_ANSWERS.search(whole).group(0)!r})"))
                continue
            if s["io"] != ("standard input", "standard output"):
                skipped.append((pid, "file input/output"))
                continue
            if not s["examples"]:
                skipped.append((pid, "no examples"))
                continue
            chosen.append((p, s, url))
            taken += 1
            log(f"  {pid:7} rating {p.get('rating')}: {s['title']}")
        if taken < int(count):
            log(f"  only {taken} of {count} problems found in {lo}-{hi}")
    for pid, why in skipped:
        log(f"  skipped {pid}: {why}")

    rows = []
    for p, s, url in chosen:
        pid = f"{p['contestId']}{p['index']}"
        d = args.out / "problems" / pid
        d.mkdir(parents=True, exist_ok=True)
        (d / "problem_description.txt").write_text(statement_text(s), encoding="utf-8", newline="\n")
        contest = contests[p["contestId"]]
        meta = {"id": f"{p['contestId']}/{p['index']}", "title": s["title"], "url": url, "contest": contest["name"],
                "date": datetime.fromtimestamp(contest["startTimeSeconds"], timezone.utc).date().isoformat(),
                "rating": p.get("rating"), "tags": p.get("tags", []), "time_limit_s": s["time_limit"],
                "memory_limit_mb": s["memory_limit"], "split": "fresh"}
        (d / "problem.json").write_text(json.dumps(meta, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        (d / "limits.json").write_text(json.dumps(limits_for(s["time_limit"], s["memory_limit"])) + "\n",
                                       encoding="utf-8")
        write_tests(d / "tests_public", s["examples"])
        rows.append({"id": meta["id"], "folder": pid, "split": "fresh", "rating": p.get("rating"), "title": s["title"],
                     "date": meta["date"], "url": url, "tags": meta["tags"], "official_tests": 0,
                     "generated_tests": 0})

    rows.sort(key=lambda r: (r["rating"] or 0, r["id"]))
    manifest = {"source": "codeforces.com (statements and examples only; no hidden tests)", "after": args.after,
                "seed": args.seed, "buckets": None if args.ids else args.buckets,
                "built": datetime.now(timezone.utc).isoformat(timespec="seconds"), "problems": rows,
                "skipped": [{"id": pid, "reason": why} for pid, why in skipped]}
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / "manifest.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    log(f"done: {len(rows)} problems in {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
