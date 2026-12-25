# Mixed pools against a single-model pool, 13 fresh hard problems (2600-3500)

DDD = 3x DeepSeek; DDG = 2x DeepSeek + Gemini; DGL = DeepSeek + Gemini + GLM-5.3 Flash; A = one DeepSeek solution,
no checks. DeepSeek is `ds17` (OpenRouter), except ds17-1: all 13 were reused from an earlier run
(`deepseek-flash` from the DeepSeek API), because their Codeforces verdicts were known. A vouch needs at least two solutions that agree. All chosen solutions were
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

**Update, 25 Dec 2026.** More solutions of the refused problems were submitted (`../final/codeforces-verdicts-refused.csv`):
2260G ds17-3 is OK, so DDD has one more false refusal (2258F was fixed, see below). All others are wrong: 2260G gemini-1
TL 13, 2264F gemini-1 and glmflash-1 WA 3, 2271H1 gemini-1 TL 17. 2264F accepts many different answers, so voting cannot work on it.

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

## Rehearsal of the final run

All 13 problems were run again from the saved replies with the fixed code, in containers without a network and
with fake keys, so nothing could be paid (`rows-rehearsal.jsonl`). 65 of 65 solutions and every helper came from
the saved replies. Of the 130 verdicts only the six expected ones changed, all on 2258F:

| Config | Vouched | Correct | Without worst-case inputs |
|---|---|---|---|
| DDD | 10 | 10 | 10 vouched: 8 correct, 1 false (2258F, TL 17), 1 not submitted |
| DDG | 9 | 9 | 9 vouched: 8 correct, 1 false (2258F, TL 17) |
| DGL | 8 | 8 | 8 vouched, 8 correct |

Which solution of an agreeing group is chosen depends on measured time and can change when times are close
(DDD on 2258F: ds17-3 in one run, ds17-2 in another).

Failures made on purpose: no network, no Gemini money left for the brute force, the run killed halfway. Each time
the problem was put off, not recorded as a refusal, and the next run finished it without duplicates or requests.
Found and fixed: a request that never left the computer was counted as spent Gemini money.

Known weak spot, left as it is: on 2255F, 2262E, 2273F and others the brute force finishes no medium input, so
answers there are compared with it on small inputs only.
