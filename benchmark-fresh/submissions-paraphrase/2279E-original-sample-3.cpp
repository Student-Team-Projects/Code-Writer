#include <bits/stdc++.h>
using namespace std;

static const int MAXH = 1 << 21;
static int hKeys[MAXH];
static uint8_t hVals[MAXH];

static inline uint32_t hashXor(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

static void insertHash(uint32_t x, int c, int mask) {
    int pos = static_cast<int>(hashXor(x)) & mask;
    while (hKeys[pos] != -1 && static_cast<uint32_t>(hKeys[pos]) != x) {
        pos = (pos + 1) & mask;
    }
    if (hKeys[pos] == -1) {
        hKeys[pos] = static_cast<int>(x);
        hVals[pos] = static_cast<uint8_t>(c);
    } else if (c < static_cast<int>(hVals[pos])) {
        hVals[pos] = static_cast<uint8_t>(c);
    }
}

static void genInsert(int start, int maxK, int curCnt, uint32_t curXor,
                      const int* vals, int m, int mask) {
    insertHash(curXor, curCnt, mask);

    if (curCnt == maxK) return;

    for (int i = start; i < m; ++i) {
        genInsert(i + 1, maxK, curCnt + 1,
                  curXor ^ static_cast<uint32_t>(vals[i]), vals, m, mask);
    }
}

static void genQuery(int start, int maxK, int curCnt, uint32_t curXor,
                     const int* vals, int m, int mask,
                     uint32_t target, int &best) {
    if (curCnt < best) {
        uint32_t need = target ^ curXor;
        int pos = static_cast<int>(hashXor(need)) & mask;
        while (hKeys[pos] != -1) {
            if (static_cast<uint32_t>(hKeys[pos]) == need) {
                int total = curCnt + static_cast<int>(hVals[pos]);
                if (total < best) best = total;
                break;
            }
            pos = (pos + 1) & mask;
        }
    }

    if (curCnt == maxK) return;
    if (curCnt + 1 >= best) return;

    for (int i = start; i < m; ++i) {
        genQuery(i + 1, maxK, curCnt + 1,
                 curXor ^ static_cast<uint32_t>(vals[i]),
                 vals, m, mask, target, best);
    }
}

static int minRemovals(const vector<int>& a, int L, int m,
                       uint32_t target, int K) {
    if (target == 0) return 0;
    if (K <= 0 || m == 0) return 1000000000;

    if (K > m) K = m;

    int m1 = m / 2;
    int m2 = m - m1;

    int lim1 = min(K, m1);

    uint64_t numA = 0;
    uint64_t comb = 1;
    for (int i = 0; i <= lim1; ++i) {
        numA += comb;
        if (i < lim1) {
            comb = comb * static_cast<uint64_t>(m1 - i) /
                   static_cast<uint64_t>(i + 1);
        }
    }

    int H = 1;
    uint64_t need = numA * 2 + 2;
    while (static_cast<uint64_t>(H) < need && H < MAXH) H <<= 1;

    int mask = H - 1;
    fill(hKeys, hKeys + H, -1);

    const int* valsA = a.data() + L;
    genInsert(0, lim1, 0, 0, valsA, m1, mask);

    const int* valsB = a.data() + L + m1;
    int lim2 = min(K, m2);

    int best = K + 1;
    genQuery(0, lim2, 0, 0, valsB, m2, mask, target, best);

    if (best <= K) return best;
    return 1000000000;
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

        vector<int> pref(n + 1, 0);
        for (int i = 0; i < n; ++i) {
            pref[i + 1] = pref[i] ^ a[i];
        }

        int M = min(n, 26);

        int basisVal[25] = {};
        uint32_t basisMask[25] = {};

        bool found = false;
        int ans = 1000000000;

        for (int i = 0; i < M; ++i) {
            int x = a[i];
            uint32_t mask = 1u << i;

            while (x != 0) {
                int b = 31 - __builtin_clz(static_cast<unsigned>(x));

                if (basisVal[b] == 0) {
                    basisVal[b] = x;
                    basisMask[b] = mask;
                    break;
                }

                x ^= basisVal[b];
                mask ^= basisMask[b];
            }

            if (x == 0) {
                int first = -1, last = -1, cnt = 0;

                for (int j = 0; j < M; ++j) {
                    if (mask & (1u << j)) {
                        if (first == -1) first = j;
                        last = j;
                        ++cnt;
                    }
                }

                ans = 2 * (last - first) - cnt + 1;
                found = true;
                break;
            }
        }

        if (!found) {
            cout << -1 << '\n';
            continue;
        }

        bool done = false;

        for (int span = 1; span < ans && !done; ++span) {
            for (int l = 0; l + span < n; ++l) {
                int r = l + span;

                uint32_t target =
                    static_cast<uint32_t>(pref[r + 1] ^ pref[l]);

                if (target == 0) {
                    ans = span;
                    done = true;
                    break;
                }

                int m = span - 1;
                if (m == 0) continue;

                int K = ans - span - 1;
                if (K < 0) continue;
                if (K > m) K = m;

                int d = minRemovals(a, l + 1, m, target, K);

                if (d <= K) {
                    int candidate = span + d;
                    if (candidate < ans) ans = candidate;
                }
            }
        }

        cout << ans << '\n';
    }

    return 0;
}
