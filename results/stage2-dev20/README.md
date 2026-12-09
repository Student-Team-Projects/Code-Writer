# Stage 2, first run: 20 dev problems

Main model `deepseek-flash` (5 samples per problem), second model `gemini-3.6-flash` (2 samples, only for the
10 easiest problems: the free Gemini quota ran out after ~22 requests). At most 2 fix requests per sample.
Scored without the hidden tests listed in `benchmark/invalid_tests.json`.

| Config | Problems | Vouched | Correct | False vouches |
|---|---|---|---|---|
| A (current loop) | 20 | 20 | 20 | 0 |
| B (5 × DeepSeek, vote) | 20 | 20 | 20 | 0 |
| B + brute force | 20 | 20 | 20 | 0 |
| C (3 DeepSeek + 2 Gemini, vote) | 10 | 10 | 10 | 0 |
| D (C + brute force), D without validator, D without max test | 10 | 10 | 10 | 0 |

Before the invalid hidden tests were excluded, C and D showed one false vouch (2021C1). It was not real: 27 of
the problem's 28 hidden tests break its constraints (sum of n up to 1.3 million where 2*10^5 is allowed), and
the chosen solution timed out only on those. 10 of the 20 problems had such tests; see `audit.json` and
`scripts/constraint_checks.py`. 2021C1, 2044G2, 2051D and 2060D keep only 1-3 valid hidden tests, so their
results are weak evidence; without them every configuration is still 16/16 (A, B) and 7/7 (C, D).

What this run shows: on these problems `deepseek-flash` almost never gives a wrong solution that passes the
examples, so there is nothing for the checks to catch and the threshold cannot be tuned (every threshold gives
the same result). The verification costs about 5 times the tokens of configuration A here. Measuring what the
checks are worth needs problems where the model does fail: harder problems, or a weaker main model (Gemini
flash accepted 2 wrong solutions out of 19 in configuration A, `results/A-dev20-gemini-3.6-flash.md`; both
problems, 2041M and 2038K, have only valid hidden tests).
