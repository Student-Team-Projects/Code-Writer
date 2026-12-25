"""A brute force whose loop bound overflows must give no answer, not a wrong one (seen on 2258F)."""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src"))
from CodeWriter.core.compiler import Compiler  # noqa: E402
from CodeWriter.utils.config_loader import Config  # noqa: E402
from CodeWriter.verify.agent import BRUTE_FLAGS, run  # noqa: E402

COUNT_MASKS = """#include <iostream>
int main() { int k; std::cin >> k; int all = 1 << k, n = 0; for (int m = 0; m < all; ++m) ++n; std::cout << n; }
"""


class BruteOverflow(unittest.TestCase):
    def test_overflow_is_not_an_answer(self):
        Config.load(None)
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "brute.cpp"
            source.write_text(COUNT_MASKS, encoding="utf-8")
            binary = Compiler().compile(str(source), flags=BRUTE_FLAGS)
            small, big = run(binary, stdin="5"), run(binary, stdin="303")
        self.assertEqual((small.ok, small.stdout, small.overflow), (True, "32", False))
        self.assertEqual((big.ok, big.overflow), (False, True))


if __name__ == "__main__":
    unittest.main()
