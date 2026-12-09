"""Disk cache of model replies, so a benchmark can be rerun (new thresholds, new checks) without paying again.

A reply is stored under a hash of everything that decides it: provider, model, think setting, the whole
conversation (system prompt included) and a `tag`. The tag tells apart requests that are identical on purpose:
the five independent solutions of a pool all start with the same prompt, so they carry tags sample-1 ...
sample-5 and get five different cached replies. The same tag and conversation always give the same reply.

Location: $CODEWRITER_CACHE, default <project>/cache/llm. CODEWRITER_CACHE=off disables it.
"""
import hashlib
import json
import os
from pathlib import Path
from typing import Optional

PROJECT_ROOT = Path(__file__).resolve().parents[3]


def cache_dir() -> Optional[Path]:
    setting = os.getenv("CODEWRITER_CACHE", "")
    if setting.lower() in ("off", "0", "no", "false"):
        return None
    return Path(setting) if setting else PROJECT_ROOT / "cache" / "llm"


def key(provider: str, model: str, think: bool, tag: str, messages: list, options: Optional[dict] = None) -> str:
    request = {"provider": provider, "model": model, "think": think, "tag": tag, "messages": messages}
    if options:  # only when set, so entries made before options existed keep their keys
        request["options"] = options
    blob = json.dumps(request, sort_keys=True, ensure_ascii=False)
    return hashlib.sha256(blob.encode("utf-8")).hexdigest()


def _path(root: Path, k: str) -> Path:
    return root / k[:2] / f"{k}.json"


def load(k: str) -> Optional[dict]:
    root = cache_dir()
    if root is None:
        return None
    path = _path(root, k)
    if not path.is_file():
        return None
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None  # a broken entry is treated as missing and overwritten


def save(k: str, entry: dict) -> None:
    root = cache_dir()
    if root is None:
        return
    path = _path(root, k)
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(".tmp")
    tmp.write_text(json.dumps(entry, ensure_ascii=False), encoding="utf-8")
    tmp.replace(path)  # atomic, so parallel runs never read half-written entries
