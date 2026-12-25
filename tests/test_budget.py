"""The OpenRouter and Gemini budget blocks. No network, no money: python -m unittest tests/test_budget.py"""
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src"))
from CodeWriter.core import budget, cache  # noqa: E402
from CodeWriter.core.client import Client  # noqa: E402
from CodeWriter.utils.exceptions import SolverException  # noqa: E402

OPTIONS = {"max_tokens": 1_000_000, "provider": {"max_price": {"prompt": 0.0, "completion": 0.30}}}  # $0.30 at worst


def reply(cost=0.05, ok=True, status=200):
    usage = {"prompt_tokens": 1, "completion_tokens": 1}
    if cost is not None:
        usage["cost"] = cost
    r = mock.Mock(ok=ok, status_code=status, text="error")
    r.json.return_value = {"choices": [{"message": {"content": "int main(){}"}}], "usage": usage}
    return r


class BudgetTest(unittest.TestCase):
    def setUp(self):
        budget._accounts.clear()
        for target, value in ((cache, "load"), (cache, "save")):
            p = mock.patch.object(target, value, return_value=None)
            p.start()
            self.addCleanup(p.stop)

    def ask(self, balance, answer, model="z/paid", options=OPTIONS):
        client = Client("", "system", model, provider="openrouter", api_key="k", options=options)
        with mock.patch.object(budget, "balance", return_value=balance), \
                mock.patch("CodeWriter.core.client.requests.post", side_effect=[answer]) as post, \
                mock.patch("CodeWriter.core.client.RETRY_DELAYS", ()):
            try:
                client.chat("hello")
            finally:
                self.sent = post.call_count

    def test_enough_money(self):
        self.ask(0.41, reply())
        self.assertEqual(self.sent, 1)
        self.assertAlmostEqual(budget._accounts["k"]["spent"], 0.05)
        self.assertAlmostEqual(budget._accounts["k"]["reserved"], 0)

    def test_block_before_sending(self):
        for balance in (0.39, 0.0, -0.07):
            budget._accounts.clear()
            with self.assertRaises(budget.BudgetError):
                self.ask(balance, reply())
            self.assertEqual(self.sent, 0)

    def test_parallel_requests_count(self):
        with mock.patch.object(budget, "balance", return_value=0.75):
            budget.reserve("", "k", 0.30)
            budget.reserve("", "k", 0.30)
            with self.assertRaises(budget.BudgetError):
                budget.reserve("", "k", 0.30)

    def test_spend_limit_of_a_run(self):
        with mock.patch.object(budget, "spend_limit", 0.50):
            self.ask(100, reply(cost=0.25))
            with self.assertRaises(budget.BudgetError):
                self.ask(100, reply())
        self.assertEqual(self.sent, 0)

    def test_lagging_balance(self):
        self.ask(0.60, reply(cost=0.25))
        with self.assertRaises(budget.BudgetError):  # the site still says 0.60, we know it is 0.35
            self.ask(0.60, reply())
        self.assertEqual(self.sent, 0)

    def test_dropped_connection_counts_as_worst_case(self):
        import requests
        with self.assertRaises(Exception):
            self.ask(1.0, requests.exceptions.ConnectionError("dropped"))
        self.assertAlmostEqual(budget._accounts["k"]["spent"], 0.30)

    def test_no_connection_costs_nothing(self):
        import requests
        with self.assertRaises(Exception):
            self.ask(1.0, requests.exceptions.ConnectTimeout("no route"))
        self.assertAlmostEqual(budget._accounts["k"]["spent"], 0)

    def test_unbounded_paid_model_refused(self):
        with self.assertRaises(budget.BudgetError):
            self.ask(100, reply(), options={})
        self.assertEqual(self.sent, 0)

    def test_free_model_not_blocked(self):
        self.ask(0, reply(), model="z/some:free", options={})
        self.assertEqual(self.sent, 1)


class GeminiBudgetTest(unittest.TestCase):
    OPTIONS = {"provider": {"max_price": {"prompt": 0.75, "completion": 3.75}, "total_budget": 1.0}}  # $0.246 at worst

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)
        for target, name, value in ((budget, "SPENT_FILE", Path(self.dir.name) / "spent.json"),
                                    (budget, "_gemini", {"spent": 0.0, "reserved": 0.0})):
            p = mock.patch.object(target, name, value)
            p.start()
            self.addCleanup(p.stop)
        for name in ("load", "save"):
            p = mock.patch.object(cache, name, return_value=None)
            p.start()
            self.addCleanup(p.stop)

    def ask(self, answer=None, text="int main(){}"):
        if answer is None:
            meta = mock.Mock(prompt_token_count=0, candidates_token_count=10_000, thoughts_token_count=30_000)
            answer = mock.Mock(text=text, usage_metadata=meta)  # costs $0.15
        client = Client("", "system", "gemini-x", provider="gemini", api_key="k", options=self.OPTIONS)
        with mock.patch("CodeWriter.core.client.genai") as genai, mock.patch("CodeWriter.core.client.RETRY_DELAYS", ()):
            send = genai.Client.return_value.models.generate_content
            send.side_effect = [answer]
            try:
                client.chat("hello")
            finally:
                self.sent = send.call_count

    def test_counts_thinking_and_keeps_the_total(self):
        self.ask()
        budget._gemini.update(spent=0.0)  # a new process
        self.ask()
        self.assertAlmostEqual(budget.gemini_spent(), 0.30)
        self.assertAlmostEqual(budget._gemini["reserved"], 0)

    def test_block_before_sending(self):
        for _ in range(5):  # 0.75 spent: 0.25 left does not cover 0.246 + the floor
            self.ask()
        with self.assertRaises(budget.BudgetError):
            self.ask()
        self.assertEqual(self.sent, 0)

    def test_limit_of_a_run(self):
        with mock.patch.object(budget, "gemini_limit", 0.30):
            self.ask()
            with self.assertRaises(budget.BudgetError):
                self.ask()
        self.assertEqual(self.sent, 0)

    def test_empty_reply_is_billed(self):
        with self.assertRaises(SolverException):
            self.ask(text="")
        self.assertAlmostEqual(budget.gemini_spent(), 0.15)

    def test_errors(self):
        refused = Exception("quota")
        refused.code = 402
        for error, cost in ((refused, 0.0), (ConnectionRefusedError("no route"), 0.0), (ConnectionError("dropped"), 0.246)):
            with self.assertRaises(SolverException):
                self.ask(error)
            self.assertAlmostEqual(budget.gemini_spent(), cost, places=3)


if __name__ == "__main__":
    unittest.main()
