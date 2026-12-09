# Stage 2 run dev20 (rescored without invalid hidden tests)

Main model: deepseek-flash, second model: gemini-3.6-flash, 10 dev problems. Costs at DeepSeek peak prices (off-peak is half).

| Config | Problems | Vouched | Correct of vouched | Precision | Coverage | False vouch | False refusal | Tokens/problem | Cost/problem |
|---|---|---|---|---|---|---|---|---|---|
| C | 10 | 10 | 10 | 100% | 100% | 0 | 0 | 57,599 | $0.051 |
| D | 10 | 10 | 10 | 100% | 100% | 0 | 0 | 65,623 | $0.060 |
| D-noval | 10 | 10 | 10 | 100% | 100% | 0 | 0 | 61,145 | $0.055 |
| D-nomax | 10 | 10 | 10 | 100% | 100% | 0 | 0 | 65,623 | $0.060 |

Threshold sweep (share of the pool the largest group needs; other checks unchanged):

| Config | t=0.2 | t=0.4 | t=0.5 | t=0.6 | t=0.8 | t=1 |
|---|---|---|---|---|---|---|
| C | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) |
| D | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) |
| D-noval | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) |
| D-nomax | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) | 10/10 (100% cov) |

Cells of the sweep: correct vouches / vouches (coverage). Precision target: 95%.
