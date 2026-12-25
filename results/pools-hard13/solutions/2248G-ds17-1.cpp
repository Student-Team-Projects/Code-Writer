#include <bits/stdc++.h>
using namespace std;

using ull = unsigned long long;

static inline long long gcdll(long long a, long long b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b) {
        long long t = a % b;
        a = b;
        b = t;
    }
    return a;
}

static inline bool bitGet(const vector<ull>& bits, int idx) {
    return ((bits[idx >> 6] >> (idx & 63)) & 1ULL) != 0;
}

// bits |= bits << shift, in-place.
static inline void orShift(vector<ull>& bits, int shift) {
    int words = (int)bits.size();
    int ws = shift >> 6;
    int bs = shift & 63;
    int maxI = words - 1 - ws;

    for (int i = maxI; i >= 0; --i) {
        ull val = bits[i];
        if (!val) continue;

        int dest = i + ws;
        bits[dest] |= val << bs;
        if (bs && dest + 1 < words) {
            bits[dest + 1] |= val >> (64 - bs);
        }
    }
}

// dst |= active << shift.
static inline void applyShift(const vector<ull>& active, int shift, vector<ull>& dst) {
    int words = (int)dst.size();
    int ws = shift >> 6;
    int bs = shift & 63;
    int maxI = words - ws;

    for (int i = 0; i < maxI; ++i) {
        ull val = active[i];
        if (!val) continue;

        int dest = i + ws;
        dst[dest] |= val << bs;
        if (bs && dest + 1 < words) {
            dst[dest + 1] |= val >> (64 - bs);
        }
    }
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int n, m, s;
    cin >> n >> m >> s;

    vector<int> c(n);
    int cmin = INT_MAX;
    long long gprod = 0;

    for (int i = 0; i < n; ++i) {
        cin >> c[i];
        cmin = min(cmin, c[i]);
        gprod = gcdll(gprod, c[i]);
    }

    vector<int> a(m), b(m);
    for (int i = 0; i < m; ++i) {
        cin >> a[i] >> b[i];
    }

    // A purchase with positive rebate can never leave balance 0.
    // We need a no-rebate purchase total, hence at least one product < a1.
    if (cmin >= a[0]) {
        for (int i = 0; i < s; ++i) cout << "NO\n";
        return 0;
    }

    const int c0 = cmin;

    if (c0 > s) {
        for (int i = 0; i < s; ++i) cout << "NO\n";
        return 0;
    }

    const int am = a[m - 1];
    const int LIM = max(s, am);

    // Representable purchase totals up to LIM using unlimited products.
    vector<char> present(LIM + 1, 0);
    for (int x : c) {
        if (x <= LIM) present[x] = 1;
    }

    int totalBits = LIM + 1;
    int words = (totalBits + 63) >> 6;
    vector<ull> reachP(words, 0);
    reachP[0] = 1;

    for (int coin = 1; coin <= LIM; ++coin) {
        if (!present[coin]) continue;

        for (long long p = coin; p <= LIM; p *= 2) {
            orShift(reachP, (int)p);
            if (p > LIM / 2) break;
        }
    }

    // R[x] = maximum rebate applicable to purchase total x.
    vector<int> R(LIM + 1, 0);
    int idx = 0;
    int curB = 0;

    for (int x = 0; x <= LIM; ++x) {
        while (idx < m && a[idx] <= x) {
            curB = b[idx];
            ++idx;
        }
        R[x] = curB;
    }

    // G = gcd of all possible net losses d = x - R(x).
    long long G = 0;

    for (int x = 1; x < am; ++x) {
        if (bitGet(reachP, x)) {
            long long d = (long long)x - R[x];
            G = gcdll(G, d);
        }
    }

    // For all sufficiently large representable x, R(x) = b[m-1].
    long long x0 = ((long long)(am + c0 - 1) / c0) * c0;
    long long d0 = x0 - b[m - 1];
    G = gcdll(G, d0);
    G = gcdll(G, gprod);

    if (G == 0) G = 1;

    // Minimum affordable profitable purchase cost.
    int Xmin = INT_MAX;
    for (int x = 1; x <= s; ++x) {
        if (bitGet(reachP, x) && R[x] > x) {
            Xmin = x;
            break;
        }
    }

    // No-profit purchases only: R(x) <= x, so d = x - R(x) >= 0.
    vector<vector<int>> groups(s + 1);
    for (int x = 1; x <= s; ++x) {
        if (!bitGet(reachP, x)) continue;

        int rx = R[x];
        if (rx <= x) {
            int d = x - rx;
            if (d > 0) {
                groups[rx].push_back(d);
            }
        }
    }

    int wordsN = (s + 1 + 63) >> 6;
    vector<ull> reachN(wordsN, 0);
    vector<ull> activeD(wordsN, 0);

    reachN[0] = 1;

    for (int v = 0; v <= s; ++v) {
        for (int d : groups[v]) {
            activeD[d >> 6] |= 1ULL << (d & 63);
        }

        if (bitGet(reachN, v)) {
            applyShift(activeD, v, reachN);
        }
    }

    for (int h = 1; h <= s; ++h) {
        bool ok = false;

        if (bitGet(reachN, h)) {
            ok = true;
        } else if (Xmin != INT_MAX && h >= Xmin && (h % G == 0)) {
            ok = true;
        }

        cout << (ok ? "YES\n" : "NO\n");
    }

    return 0;
}
