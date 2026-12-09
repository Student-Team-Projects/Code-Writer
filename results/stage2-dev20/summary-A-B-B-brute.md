# Stage 2 run dev20 (rescored without invalid hidden tests)

Main model: deepseek-flash, second model: -, 20 dev problems. Costs at DeepSeek peak prices (off-peak is half).

| Config | Problems | Vouched | Correct of vouched | Precision | Coverage | False vouch | False refusal | Tokens/problem | Cost/problem |
|---|---|---|---|---|---|---|---|---|---|
| A | 20 | 20 | 20 | 100% | 100% | 0 | 0 | 22,495 | $0.026 |
| B | 20 | 20 | 20 | 100% | 100% | 0 | 0 | 123,930 | $0.141 |
| B-brute | 20 | 20 | 20 | 100% | 100% | 0 | 0 | 132,705 | $0.151 |

Threshold sweep (share of the pool the largest group needs; other checks unchanged):

| Config | t=0.2 | t=0.4 | t=0.5 | t=0.6 | t=0.8 | t=1 |
|---|---|---|---|---|---|---|
| B | 20/20 (100% cov) | 20/20 (100% cov) | 20/20 (100% cov) | 20/20 (100% cov) | 20/20 (100% cov) | 20/20 (100% cov) |
| B-brute | 20/20 (100% cov) | 20/20 (100% cov) | 20/20 (100% cov) | 20/20 (100% cov) | 20/20 (100% cov) | 19/19 (95% cov) |

Cells of the sweep: correct vouches / vouches (coverage). Precision target: 95%.
