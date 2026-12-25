# Rules of the final run, written before it

**Settings (not changed any more):** pools DDD, DDG, DGL of three; brute force by Gemini, other helpers by ds17;
30 small, 10 medium, 2 max and 10 worst-case inputs; at least two solutions must agree; up to 2 fixes per
solution and 3 per helper; variants full, no-brute, no-hard. All solutions, ds17-1 included, are made anew.
Up to 15 new problems that were not used for tuning.

**Order:** 3 problems first, then a check that the run itself is healthy, then the rest into the same `--out`.
`--limit` and `--second-limit` count per process, so the second part gets only what the first part left.

**A failure of our code** may be fixed and recomputed from the saved replies, for all problems at once:
no network, no balance, Docker, runner, compiler call, comparison of outputs, a crash of the script.

**A result, not a failure:** a wrong, slow or missing validator, generator, brute force or solution written by a
model. It is counted as it is. It is not repaired and no problem is removed because of it.

**If money runs out:** fewer problems, taken in the order of the list; the pools stay the same.

## Problems

`benchmark-final/manifest.json`: 15 problems from rounds since 2026-08-01, none used before. All usable ones rated
2500+ (7) and 2400 (5), filled up with 3 random ones rated 2300. Left out by hand before the run: 2261F1, 2261F2 and
2268F (many correct answers), 2257F1 (easy version of 2257F2), 2255E2 and 2271H2 (hard versions of tuning problems).

Order (shuffled with seed 2026), first three first: 2262C, 2258D, 2279D | 2267G, 2264E2, 2266H, 2277F, 2276F,
2258E, 2268E, 2260F, 2257F2, 2248F, 2275H, 2267F2.
