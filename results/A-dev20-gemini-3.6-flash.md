# Benchmark run A-dev20

Configuration A: current loop, no extra checks. Split: dev, dataset revision fbe3f6e903.

## gemini-3.6-flash

- Problems: 20
- Correct (passed all hidden tests): **17/20**
- Accepted by the loop (passed the examples): 19/20
- Accepted but wrong on hidden tests: 2 (11% of accepted)
- Stopped by API errors: 1
- Tokens: 188,193 in total, 9,409 per problem
- Solve time: 82 s per problem

| Problem | Rating | Attempts | Accepted | Correct | Why not |
|---|---|---|---|---|---|
| 2008/A | 800 | 1 | yes | yes |  |
| 2050/A | 800 | 1 | yes | yes |  |
| 2033/B | 900 | 1 | yes | yes |  |
| 2009/C | 1100 | 1 | yes | yes |  |
| 2060/D | 1100 | 1 | yes | yes |  |
| 2051/D | 1200 | 1 | yes | yes |  |
| 2021/C1 | 1300 | 1 | yes | yes |  |
| 2028/B | 1400 | 1 | yes | yes |  |
| 2038/A | 1400 | 1 | yes | yes |  |
| 2050/E | 1500 | 1 | yes | yes |  |
| 2030/D | 1700 | 1 | yes | yes |  |
| 2005/C | 1800 | 1 | yes | yes |  |
| 2043/D | 1800 | 1 | yes | yes |  |
| 2044/G2 | 1900 | 1 | yes | yes |  |
| 2041/M | 2000 | 1 | yes | no | Test Case Failure |
| 2038/K | 2100 | 1 | yes | no | Test Case Failure |
| 2009/G2 | 2200 | 1 | yes | yes |  |
| 2033/G | 2200 | 1 | yes | yes |  |
| 2023/C | 2400 | 1 | no | no | API error |
| 2063/F1 | 2400 | 1 | yes | yes |  |
