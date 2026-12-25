"""Keeps the OpenRouter and Gemini balances from going below zero.

OpenRouter lets a request run into debt. Before each paid request the worst case is reserved: the longest reply
allowed (max_tokens) at the highest price allowed (provider.max_price, which OpenRouter enforces). If the balance
minus everything reserved would fall below FLOOR, the request is not sent and BudgetError is raised.

Reservations are shared by the threads of one process, not between processes: run one paid job at a time.

Gemini does not report its balance to an API key, so its spending is counted here and kept between runs in
cache/spent-gemini.json. A Gemini model is guarded when its options.provider holds max_price (the price of the
model, $ per 1M tokens) and total_budget (dollars all runs together may spend). After a top-up raise total_budget.
"""
import json
import threading
from pathlib import Path
from typing import Dict, List, Optional

import requests

from ..utils.exceptions import SolverException

FLOOR = 0.10  # dollars that always stay on the account
spend_limit: Optional[float] = None  # dollars this process may spend in total (None = only the floor applies)
gemini_limit: Optional[float] = None  # the same for Gemini
GEMINI_MAX_TOKENS = 65536  # longest Gemini reply, thinking included; sent with every guarded request
SPENT_FILE = Path(__file__).resolve().parents[3] / "cache" / "spent-gemini.json"
_gemini = {"spent": 0.0, "reserved": 0.0}  # this process
_lock = threading.Lock()
_accounts: Dict[str, Dict] = {}  # API key -> {"start", "spent", "reserved"}


class BudgetError(SolverException):
    """The request could take the balance below the floor, or its worst-case price is unknown."""


def worst_case(messages: List[Dict], options: Dict) -> float:
    price = (options.get("provider") or {}).get("max_price") or {}
    if not options.get("max_tokens") or "prompt" not in price or "completion" not in price:
        raise BudgetError("Paid OpenRouter models need options.max_tokens and options.provider.max_price "
                          "{prompt, completion} ($ per 1M tokens) in codewriter.json, so that the cost is bounded.")
    # A token is at least one byte, so the byte count is an upper bound for the prompt
    prompt = sum(len(m["content"].encode("utf-8")) + 50 for m in messages)
    return (prompt * price["prompt"] + options["max_tokens"] * price["completion"]) / 1e6


def balance(base_url: str, api_key: str) -> float:
    response = requests.get(f"{base_url}/credits", headers={"Authorization": f"Bearer {api_key}"}, timeout=60)
    response.raise_for_status()
    data = response.json()["data"]
    return data["total_credits"] - data["total_usage"]


def reserve(base_url: str, api_key: str, amount: float) -> None:
    with _lock:
        now = balance(base_url, api_key)
        account = _accounts.setdefault(api_key, {"start": now, "spent": 0.0, "reserved": 0.0})
        # The reported balance can lag behind, so our own count of what was spent is used as well
        left = min(now, account["start"] - account["spent"]) - account["reserved"]
        if left - amount < FLOOR:
            raise BudgetError(f"Budget block: ${left:.3f} is free on OpenRouter and this request may cost up to "
                              f"${amount:.3f}; ${FLOOR:.2f} must stay. Request not sent.")
        used = account["spent"] + account["reserved"]
        if spend_limit is not None and used + amount > spend_limit:
            raise BudgetError(f"Budget block: this run may spend ${spend_limit:.2f}, ${used:.3f} is used or "
                              f"reserved and this request may cost up to ${amount:.3f}. Request not sent.")
        account["reserved"] += amount


def settle(api_key: str, amount: float, cost: Optional[float]) -> None:
    """Replace a reservation by the real cost; None (unknown, e.g. the connection dropped) counts as the worst case."""
    with _lock:
        account = _accounts[api_key]
        account["reserved"] -= amount
        account["spent"] += amount if cost is None else cost


def gemini_spent() -> float:
    """Dollars spent by all guarded Gemini requests so far. A damaged file raises: guessing could overspend."""
    return json.loads(SPENT_FILE.read_text(encoding="utf-8"))["spent"] if SPENT_FILE.is_file() else 0.0


def gemini_cost(options: Dict, input_tokens: int, output_tokens: int) -> float:
    price = options["provider"]["max_price"]
    return (input_tokens * price["prompt"] + output_tokens * price["completion"]) / 1e6


def reserve_gemini(messages: List[Dict], options: Dict) -> float:
    amount = worst_case(messages, dict(options, max_tokens=GEMINI_MAX_TOKENS))
    with _lock:
        left = options["provider"]["total_budget"] - gemini_spent() - _gemini["reserved"]
        if left - amount < FLOOR:
            raise BudgetError(f"Budget block: ${left:.3f} of the Gemini budget is free and this request may cost up "
                              f"to ${amount:.3f}; ${FLOOR:.2f} must stay. Request not sent.")
        used = _gemini["spent"] + _gemini["reserved"]
        if gemini_limit is not None and used + amount > gemini_limit:
            raise BudgetError(f"Budget block: this run may spend ${gemini_limit:.2f} on Gemini, ${used:.3f} is used "
                              f"or reserved and this request may cost up to ${amount:.3f}. Request not sent.")
        _gemini["reserved"] += amount
    return amount


def settle_gemini(amount: float, cost: Optional[float]) -> None:
    with _lock:
        cost = amount if cost is None else cost
        _gemini["reserved"] -= amount
        _gemini["spent"] += cost
        total = gemini_spent() + cost
        SPENT_FILE.parent.mkdir(parents=True, exist_ok=True)
        tmp = SPENT_FILE.with_suffix(".tmp")
        tmp.write_text(json.dumps({"spent": round(total, 6)}), encoding="utf-8")
        tmp.replace(SPENT_FILE)
