# Mixed pools against a single-model pool, 13 fresh hard problems (2600-3500)

DDD = 3x DeepSeek; DDG = 2x DeepSeek + Gemini; DGL = DeepSeek + Gemini + GLM-5.3 Flash; A = one DeepSeek solution,
no checks. DeepSeek is `ds17`; a vouch needs at least two solutions that agree. All chosen solutions were
submitted to Codeforces by hand (`codeforces-verdicts.csv`). These problems were also used for tuning: this is
not the final experiment.

| Config | Vouched | Correct | False vouch | Known false refusals | Cost/problem |
|---|---|---|---|---|---|
| A | 13 | 9 (69%) | 4 | - | $0.028 |
| DDD | 9 | 9 | 0 | 1 | $0.120 |
| DDG | 8 | 8 | 0 | 2 | $0.259 |
| DGL | 7 | 7 | 0 | 3 | $0.351 |

9 of 9 is still a small sample: the 95% target is not proven (one-sided 95% lower bound about 72%).
"Known" refusals: on 2264F, 2271H1 and 2260G only one solution of the pool was submitted.

- Every pool refused all four problems whose A solution is wrong.
- Mixing did not help here. Gemini and GLM agree with the others less often, so the mixed pools refuse more
  (2268D; 2248G for DGL). No case was seen of DeepSeek solutions agreeing on a wrong answer, the case mixing is for.

## 2258F: a wrong brute force

All pools refused because the brute force disagreed, yet the solutions the pools chose without the brute force
are accepted. The brute force loops to `1 << k`; with k = 303 that overflows, so it tried a fraction of the cases
and quickly printed a wrong answer instead of timing out. Brute forces are now compiled with overflow checks
(`BRUTE_FLAGS`), and an input that overflows is skipped like a timeout. On the saved inputs of all 13 problems
this changes the answers of 2258F only (on 2271H1 timeouts became overflows, both skipped).

2258F was verified again with the fix, at no cost (`rows-2258F-fixed.jsonl`; the table above is from before it):

- All three pools vouch. DDG and DGL chose accepted solutions; DDD chose ds17-3, not submitted yet.
- Without the worst-case inputs DDD and DDG choose ds17-1, which gets TL 17: two false vouches that the
  worst-case inputs prevent.
