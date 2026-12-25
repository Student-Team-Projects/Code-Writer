#include <iostream>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <cstring>

using namespace std;

static const int INF_COST = 1000;

/*
  For a non-empty subset S of positions with xor of a[i] over S equal to 0,
  the minimum number of operations to create a zero is

      2 * (max(S) - min(S)) + 1 - |S|.

  Thus we only need to find a non-empty zero-xor subset minimizing this value.
*/

// Solves one window [start, start + len).
// Only values smaller than upperBound are interesting.
static int solveWindow(const vector<int>& a, int start, int len, int upperBound) {
    if (len <= 0) return upperBound;

    // Build a linear basis and a basis of all zero-xor coefficient masks.
    int basisVec[25];
    uint64_t basisCoeff[25];
    memset(basisVec, 0, sizeof(basisVec));
    memset(basisCoeff, 0, sizeof(basisCoeff));

    vector<uint64_t> ker;
    int rank = 0;

    for (int j = 0; j < len; ++j) {
        int x = a[start + j];
        uint64_t coeff = 1ULL << j;
        bool inserted = false;

        for (int bit = 24; bit >= 0; --bit) {
            if (((x >> bit) & 1) == 0) continue;

            if (basisVec[bit] != 0) {
                x ^= basisVec[bit];
                coeff ^= basisCoeff[bit];
            } else {
                basisVec[bit] = x;
                basisCoeff[bit] = coeff;
                ++rank;
                inserted = true;
                break;
            }
        }

        if (!inserted) {
            // Non-trivial relation.
            ker.push_back(coeff);
        }
    }

    const int k = (int)ker.size();
    if (k == 0) return upperBound; // No zero-xor non-empty subset.

    // Choose the faster method: enumerate kernel or DP over the span.
    uint64_t enumOps = (k < 63 ? (1ULL << k) : UINT64_MAX);
    uint64_t dpOps;
    if (rank < 63) {
        dpOps = (uint64_t)len * (1ULL << rank);
    } else {
        dpOps = UINT64_MAX;
    }

    bool useEnum = (enumOps <= dpOps);

    if (useEnum) {
        int best = upperBound;

        uint64_t support = 0;
        uint64_t prevGray = 0;
        uint64_t total = 1ULL << k;

        for (uint64_t idx = 1; idx < total; ++idx) {
            uint64_t gray = idx ^ (idx >> 1);
            uint64_t diff = gray ^ prevGray;
            int bit = __builtin_ctzll(diff);

            support ^= ker[bit];
            prevGray = gray;

            int sz = __builtin_popcountll(support);
            int mn = __builtin_ctzll(support);
            int mx = 63 - __builtin_clzll(support);

            int cost = 2 * (mx - mn) + 1 - sz;
            if (cost < best) best = cost;
        }

        return best;
    }

    // DP over the linear span of the window.
    int bVec[25];
    int bCoord[25];
    memset(bVec, 0, sizeof(bVec));
    memset(bCoord, 0, sizeof(bCoord));

    vector<int> coord(len);
    int r = 0;

    for (int j = 0; j < len; ++j) {
        int x = a[start + j];
        int c = 0;

        for (int bit = 24; bit >= 0; --bit) {
            if (((x >> bit) & 1) == 0) continue;

            if (bVec[bit] != 0) {
                x ^= bVec[bit];
                c ^= bCoord[bit];
            } else {
                bVec[bit] = x;
                bCoord[bit] = (1 << r);
                c ^= (1 << r);
                ++r;
                break;
            }
        }

        coord[j] = c;
    }

    int states = 1 << r;
    vector<unsigned char> cur(states, 255);
    vector<unsigned char> nxt(states, 255);

    int best = upperBound;

    for (int pos = 0; pos < len; ++pos) {
        fill(nxt.begin(), nxt.end(), 255);

        int v = coord[pos];

        for (int mask = 0; mask < states; ++mask) {
            int val = cur[mask];
            if (val >= best) continue;

            // Do not select this position: it is an internal zero.
            int nv1 = val + 2;
            if (nv1 < best && nv1 < nxt[mask]) {
                nxt[mask] = (unsigned char)nv1;
            }

            // Select this position.
            int nmask = mask ^ v;
            int nv2 = val + 1;
            if (nv2 < best && nv2 < nxt[nmask]) {
                nxt[nmask] = (unsigned char)nv2;
            }
        }

        // Start a new subset at this position.
        if (0 < best && nxt[v] > 0) {
            nxt[v] = 0;
        }

        if (nxt[0] < best) {
            best = nxt[0];
        }

        cur.swap(nxt);
    }

    return best;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int T;
    cin >> T;

    while (T--) {
        int n;
        cin >> n;

        vector<int> a(n);
        bool hasZero = false;

        for (int i = 0; i < n; ++i) {
            cin >> a[i];
            if (a[i] == 0) hasZero = true;
        }

        if (hasZero) {
            cout << 0 << '\n';
            continue;
        }

        if (n <= 26) {
            int ans = solveWindow(a, 0, n, INF_COST);
            if (ans >= INF_COST) cout << -1 << '\n';
            else cout << ans << '\n';
            continue;
        }

        // Any 26 consecutive vectors are linearly dependent.
        // Get an upper bound using all length-26 windows.
        int upper = INF_COST;

        for (int start = 0; start + 26 <= n; ++start) {
            int cur = solveWindow(a, start, 26, INF_COST);
            if (cur < upper) upper = cur;
        }

        // If the best local value is 49, the whole array's period structure
        // forces the answer to be exactly 49.
        if (upper == 49) {
            cout << 49 << '\n';
            continue;
        }

        int best = upper;

        // Any subset with cost < upper has span < upper.
        // Therefore it is contained in some window of length upper.
        int w = min(n, upper);

        for (int start = 0; start + w <= n; ++start) {
            int cur = solveWindow(a, start, w, best);
            if (cur < best) best = cur;
            if (best == 0) break;
        }

        cout << best << '\n';
    }

    return 0;
}
