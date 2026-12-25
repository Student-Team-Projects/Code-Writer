#include <iostream>
#include <vector>
#include <algorithm>

using namespace std;

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int n;
    if (!(cin >> n)) return 0;

    vector<long long> m(n + 1);
    for (int i = 1; i <= n; ++i) cin >> m[i];

    const int K = n / 4;

    long long pow2[25], pow3[20];
    pow2[0] = 1;
    for (int i = 1; i < 25; ++i) pow2[i] = pow2[i - 1] * 2;
    pow3[0] = 1;
    for (int i = 1; i < 20; ++i) pow3[i] = pow3[i - 1] * 3;

    long long answer = 0;

    vector<int> L;
    vector<int> Rarr;

    // Maximum width of one DP row is small for n <= 5 * 10^5.
    const int MAX_WIDTH = 32;
    long long w[MAX_WIDTH];

    for (int q = 1; q <= K; ++q) {
        if (q % 2 == 0 || q % 3 == 0) continue;

        int bmax = -1;
        for (int y = 0; y < 20; ++y) {
            long long c0 = 1LL * q * pow3[y];
            if (c0 > K) break;
            bmax = y;
        }

        const int maxY = bmax + 1;

        L.assign(maxY + 1, -1);
        for (int y = 0; y <= bmax; ++y) {
            long long denom = 1LL * q * pow3[y];
            int t = (int)(K / denom);
            L[y] = 31 - __builtin_clz((unsigned)t);
        }

        Rarr.assign(maxY + 1, -1);
        for (int y = 0; y <= maxY; ++y) {
            int r = -1;

            if (L[y] >= 0) {
                r = max(r, L[y] + 2);
            }
            if (y >= 1 && L[y - 1] >= 0) {
                r = max(r, L[y - 1]);
            }

            Rarr[y] = r;
        }

        // State bit = 1 means the number is kept, 0 means it is removed.
        // DP row y stores the minimum removal cost for processed rows >= y.

        int topY = maxY;
        int Rtop = Rarr[topY];
        int topSize = 1 << (Rtop + 1);

        vector<long long> dp(topSize);

        long long total = 0;
        long long baseVal = 1LL * q * pow3[topY];

        for (int x = 0; x <= Rtop; ++x) {
            long long v = baseVal * pow2[x];
            long long cost = m[(int)v];
            w[x] = cost;
            total += cost;
        }

        dp[0] = total;
        for (int mask = 1; mask < topSize; ++mask) {
            int b = __builtin_ctz((unsigned)mask);
            dp[mask] = dp[mask ^ (1 << b)] - w[b];
        }

        for (int y = maxY - 1; y >= 0; --y) {
            int Rprev = Rarr[y + 1];
            int prevSize = 1 << (Rprev + 1);

            // Subset minimum transform:
            // dp[mask] = min(dp[submask]) over all submask ⊆ mask.
            int bits = Rprev + 1;
            for (int b = 0; b < bits; ++b) {
                int step = 1 << b;
                int block = step << 1;

                for (int blockStart = 0; blockStart < prevSize; blockStart += block) {
                    for (int off = 0; off < step; ++off) {
                        int idx = blockStart + step + off;
                        long long cand = dp[idx - step];
                        if (cand < dp[idx]) dp[idx] = cand;
                    }
                }
            }

            int Rcur = Rarr[y];
            int currSize = 1 << (Rcur + 1);

            vector<long long> cur(currSize);

            total = 0;
            baseVal = 1LL * q * pow3[y];

            for (int x = 0; x <= Rcur; ++x) {
                long long v = baseVal * pow2[x];
                long long cost = m[(int)v];
                w[x] = cost;
                total += cost;
            }

            cur[0] = total;
            for (int mask = 1; mask < currSize; ++mask) {
                int b = __builtin_ctz((unsigned)mask);
                cur[mask] = cur[mask ^ (1 << b)] - w[b];
            }

            int fullPrev = prevSize - 1;
            int lm = 0;
            if (L[y] >= 0) {
                lm = (1 << (L[y] + 1)) - 1;
            }

            for (int mask = 0; mask < currSize; ++mask) {
                // Edge c at row y is broken if at least one of
                // c, 2c, 4c in row y or 3c in row y + 1 is removed.
                int triple = mask & (mask >> 1) & (mask >> 2);
                int forcedZero = triple & lm;
                forcedZero &= fullPrev;

                int allowedPrev = fullPrev ^ forcedZero;
                cur[mask] += dp[allowedPrev];
            }

            dp.swap(cur);
        }

        long long best = dp[0];
        for (size_t i = 1; i < dp.size(); ++i) {
            if (dp[i] < best) best = dp[i];
        }

        answer += best;
    }

    cout << answer << '\n';
    return 0;
}
