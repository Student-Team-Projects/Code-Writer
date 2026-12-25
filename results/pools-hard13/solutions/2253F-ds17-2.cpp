#include <bits/stdc++.h>
using namespace std;

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int n;
    if (!(cin >> n)) return 0;

    vector<long long> cost(n + 1);
    for (int i = 1; i <= n; ++i) cin >> cost[i];

    // Maximum power-of-two mask size needed for a component.
    int maxW = 0;
    long long pw = 1;
    while (pw <= n) {
        ++maxW;
        pw <<= 1;
    }
    size_t maxLen = size_t(1) << maxW;

    vector<long long> dpNext, dpCur, costMask;
    dpNext.reserve(maxLen);
    dpCur.reserve(maxLen);
    costMask.reserve(maxLen);

    long long answer = 0;

    // Every number has a unique representation b * 2^i * 3^j with gcd(b, 6) = 1.
    // Components with different b are independent.
    for (int b = 1; b <= n / 4; ++b) {
        if (b % 2 == 0 || b % 3 == 0) continue;

        int rowBase[32];
        int rowW[32];
        int rows = 0;

        long long curBase = b;
        while (curBase <= n) {
            rowBase[rows] = static_cast<int>(curBase);

            int w = 0;
            long long v = curBase;
            while (v <= n) {
                ++w;
                v <<= 1;
            }
            rowW[rows] = w;

            ++rows;
            curBase *= 3;
        }

        // Initialize the topmost row. It cannot contain a complete edge.
        int top = rows - 1;
        int wTop = rowW[top];
        int lenTop = 1 << wTop;
        dpNext.resize(lenTop);

        long long rowCost[32];
        int val = rowBase[top];
        for (int i = 0; i < wTop; ++i) {
            rowCost[i] = cost[val];
            val *= 2;
        }

        dpNext[0] = 0;
        for (int mask = 1; mask < lenTop; ++mask) {
            int bit = __builtin_ctz(static_cast<unsigned>(mask));
            dpNext[mask] = dpNext[mask & (mask - 1)] + rowCost[bit];
        }

        // Process rows from top to bottom.
        for (int r = rows - 2; r >= 0; --r) {
            int wNext = rowW[r + 1];
            int lenNext = 1 << wNext;

            // Superset-minimum transform:
            // dpNext[m] becomes min(dpNext[superset of m]).
            for (int bit = 0; bit < wNext; ++bit) {
                int step = 1 << bit;
                int jump = step << 1;
                for (int start = 0; start < lenNext; start += jump) {
                    int high = start + step;
                    for (int k = 0; k < step; ++k) {
                        if (dpNext[high + k] < dpNext[start + k]) {
                            dpNext[start + k] = dpNext[high + k];
                        }
                    }
                }
            }

            int wCur = rowW[r];
            int lenCur = 1 << wCur;
            int allMask = lenCur - 1;

            dpCur.resize(lenCur);
            costMask.resize(lenCur);

            val = rowBase[r];
            for (int i = 0; i < wCur; ++i) {
                rowCost[i] = cost[val];
                val *= 2;
            }

            costMask[0] = 0;
            for (int mask = 1; mask < lenCur; ++mask) {
                int bit = __builtin_ctz(static_cast<unsigned>(mask));
                costMask[mask] = costMask[mask & (mask - 1)] + rowCost[bit];
            }

            for (int mask = 0; mask < lenCur; ++mask) {
                // A bit is 1 if that number is removed.
                // For every triple of kept numbers at positions i, i+1, i+2,
                // the corresponding number in the next row must be removed.
                int kept = (~mask) & allMask;
                int required = kept & (kept >> 1) & (kept >> 2);

                dpCur[mask] = costMask[mask] + dpNext[required];
            }

            dpNext.swap(dpCur);
        }

        int len0 = 1 << rowW[0];
        long long best = dpNext[0];
        for (int mask = 1; mask < len0; ++mask) {
            if (dpNext[mask] < best) best = dpNext[mask];
        }
        answer += best;
    }

    cout << answer << '\n';
    return 0;
}
