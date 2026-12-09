# Stage 2 run fresh15

Main model: deepseek-flash, second: -, strong (E): -, agents: deepseek-flash; 15 fresh problems, pool samples with at most 2 fixes. Costs at DeepSeek peak prices (off-peak is half); free-tier models count as $0.

| Config | Problems | Vouched | Correct of vouched (precision) | Coverage | False vouch | False refusal | Tokens/problem | Cost/problem |
|---|---|---|---|---|---|---|---|---|
| A | 15 | 14 | 14/14 (100%) | 93% | 0 | 0 | 45,890 | $0.053 |
| B | 15 | 13 | 13/13 (100%) | 87% | 0 | 1 | 236,414 | $0.274 |
| B-brute | 15 | 10 | 10/10 (100%) | 67% | 0 | 4 | 263,970 | $0.306 |

Threshold sweep (share of the pool the largest group needs; other checks unchanged):

| Config | t=0.2 | t=0.4 | t=0.5 | t=0.6 | t=0.8 | t=1 |
|---|---|---|---|---|---|---|
| B | 13/13 (100%), cov 87% | 13/13 (100%), cov 87% | 13/13 (100%), cov 87% | 13/13 (100%), cov 87% | 13/13 (100%), cov 87% | 12/12 (100%), cov 80% |
| B-brute | 10/10 (100%), cov 67% | 10/10 (100%), cov 67% | 10/10 (100%), cov 67% | 10/10 (100%), cov 67% | 10/10 (100%), cov 67% | 9/9 (100%), cov 60% |

Precision target: 95%. False refusal: "not sure" although a pool solution is known to be correct.
