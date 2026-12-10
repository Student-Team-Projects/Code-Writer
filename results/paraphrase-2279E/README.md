# Paraphrase test and the first false vouch (2279E)

## Paraphrase test

Does deepseek-flash solve fresh problems itself, or does it recognise them? Each problem was solved from its
original statement and from a rewritten one (new story, names and title, same task; `benchmark-fresh/rewritten/`).
Solutions were submitted to Codeforces by hand (`benchmark-fresh/submissions-paraphrase/verdicts.csv`).

| problem | rating | statement | pass the examples | Codeforces |
|---|---|---|---|---|
| 2285E | 2500 | rewritten | 3/3 | 3 OK |
| 2279E | 2800 | original | 3/3 | 2 OK, 1 TL (test 37) |
| 2279E | 2800 | rewritten | 3/3 | 1 OK, 2 TL (tests 37, 39) |

The rewritten statements are solved as well as the original ones: the model solves the problems, it does not
recognise them.

The first 2279E run failed on every sample because of two bugs, both fixed since:

- The runner counted the memory of the Python process that started the program (~26 MB), so every program got
  MLE under 2279E's 16 MB limit. A small launcher now measures the program's own peak
  (`scripts/check_runner.py` checks it).
- DeepSeek stops at 65,536 output tokens by default, and 2279E needs 66k-110k (mostly reasoning), so the code
  was cut off. The `deepseek-long` model entry asks for up to 131,072.

## The first false vouch

The six 2279E solutions were given to the verifier as a pool (`scripts/verify_problem.py --solutions ...`,
helper agents deepseek-long, brute force gemini). sol1, sol4 and sol6 get TL on Codeforces.

**Verdict: VOUCH for sol1, which gets TL. A false vouch.** (`verify-report-random-max.json`)

All six solutions give the same answers on 39 inputs and match the brute force, so the answers are right; the
problem is speed. Why the time check missed it:

1. The generator's max inputs are random numbers. On random input every solution finishes in 0.01-0.04 s; the
   tests that cause TL are built on purpose (test 37: 25 numbers repeated twice, so the answer is far away).
2. Only the chosen solution was timed on the max inputs, and it was chosen first in its group.
3. A run counted as too slow only at the hard limit (twice the time limit).

## The fix (general, not for this problem)

Both behind flags, so the earlier configurations stay as they were:

- `--hard-max N` (`Settings.hard_max`): a separate agent (`config/prompts/verify/hard.txt`) writes worst-case
  max inputs: it is asked which algorithms people would try, including too-slow ones, and what makes each slow
  (the answer far away or missing, maximal structure instead of random noise, extreme values and shapes); the
  seed picks between several such families.
- `--max-test-all` (`Settings.max_test_all`): every member of the largest group is timed on all max inputs,
  running longer than the time limit counts as TLE, and the fastest member that fits is chosen.

`benchmark_verify.py` has them as configurations `B-hard` and `D-hard`.

The prompt was written after seeing test 37; "periodic or repeated patterns" is one of its families, a usual
worst case but also this test's. So a rerun on 2279E only shows that the mechanism works; the precision of the
fix has to be measured on other problems.

### Rerun on 2279E with `--hard-max 10 --max-test-all`

Same pool, same validator, generator and brute force (from the reply cache); only the worst-case agent is new
(one request, 47k output tokens). `verify-report-hard-max.json`.

| solution | Codeforces | slowest of 12 max inputs (TL 7 s, killed at 14 s) | verifier |
|---|---|---|---|
| sol1 | TL | 14.0 s, TLE on 10 of 10 worst-case inputs | too slow |
| sol2 | OK | 0.017 s | **chosen** |
| sol3 | OK | 4.98 s | fits |
| sol4 | TL | 14.0 s, TLE on 10 of 10 | too slow |
| sol5 | OK | 0.96 s | fits |
| sol6 | TL | 8.9 s, TLE on 5 of 10 | too slow |

**Verdict: VOUCH for sol2 (OK on Codeforces).** The verifier separates the three TL solutions from the three
OK ones exactly as Codeforces does. The two random max inputs alone pass all six.
