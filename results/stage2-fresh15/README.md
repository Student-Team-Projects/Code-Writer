# Stage 2: 15 fresh Codeforces problems, deepseek-flash

Problems from contests of 18 October - 22 November 2026 (after the model's release), 5 each rated 1700-2000,
2100-2400 and 2500-2900 (`benchmark-fresh/manifest.json`). No hidden tests: every vouched solution was submitted to
Codeforces by hand; all 14 got OK (`codeforces-verdicts.csv`).

| Config | Vouched | Correct | False vouches | False refusals |
|---|---|---|---|---|
| A (1 solution, examples only) | 14 / 15 | 14 | 0 | 0 |
| B (5 solutions, vote) | 13 / 15 | 13 | 0 | 1 (2284F) |
| B + brute force (DeepSeek's own) | 10 / 15 | 10 | 0 | 4 (2283E, 2272F, 2285F, 2284F) |

- deepseek-flash solved 14 of 15 problems up to rating 2700 on the first try (2279E, rated 2800, failed the examples
  in all 5 samples). It reasons 15-40 thousand tokens per problem. Asked about the problems by number and title alone,
  it recognised none of them, fresh or old, and gives June 2024 as its knowledge cutoff: there is no sign that it had
  seen them. A cheap reasoning model of late 2026 is simply this strong at this level.
- The checks caught nothing, because there was nothing to catch, and cost coverage: the brute force DeepSeek wrote
  disagreed with correct solutions on 3 problems, and on 2284F every solution failed some generated input although
  Codeforces accepted it (analysed on 25 Dec: the input was fine; the old runner
  counted the 290 MB of our own Python process as the solution's memory. Fixed on 9 Dec, all five solutions now pass).
- To measure what the checks are worth, the setting needs solutions that are actually wrong: harder problems
  (2800+) or weaker models.

`solutions/` holds the 14 solutions that Codeforces accepted (deepseek-flash, sample 1 of each problem), as they
were submitted.
