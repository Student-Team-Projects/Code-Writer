#include <iostream>
#include <vector>
using namespace std;

const long long MOD = 998244353;
const int MAXK = 62;     // Enough for all values up to 10^18
const int MAXD = 4096;   // Larger than any possible g(N), which is O(log^2 N)

vector<vector<int>> corrPref;
long long prefBeforeArr[MAXK + 2];

inline int floor_log2_ull(unsigned long long x) {
    int k = 0;
    if (x >= (1ULL << 32)) { x >>= 32; k += 32; }
    if (x >= (1ULL << 16)) { x >>= 16; k += 16; }
    if (x >= (1ULL << 8))  { x >>= 8;  k += 8;  }
    if (x >= (1ULL << 4))  { x >>= 4;  k += 4;  }
    if (x >= (1ULL << 2))  { x >>= 2;  k += 2;  }
    if (x >= (1ULL << 1))  { x >>= 1;  k += 1;  }
    return k;
}

// g(N) = f(N + 1) + 1, with g(0) = 2.
long long gval(unsigned long long N) {
    if (N == 0) return 2;
    if (N == 1) return 4;

    unsigned long long Y = N + 2;
    int k = floor_log2_ull(Y);

    unsigned long long p2 = 1ULL << k;
    unsigned long long start = p2 - 2; // v_k
    unsigned long long x = N - start;   // 0 <= x < 2^k

    if (x == 0) return (long long)k + 1;

    long long gx = gval(x);
    unsigned long long d = p2 - x; // distance to the next block value, d >= 1
    long long best = gx;
    long long other = (long long)d + 1;
    if (other < best) best = other;

    return (long long)(k + 1) + best;
}

// Returns sum_{N=0}^{M} g(N) modulo MOD.
long long Gpref(long long M) {
    if (M < 0) return 0;
    if (M == 0) return 2 % MOD;
    if (M == 1) return 6 % MOD;

    unsigned long long MM = (unsigned long long)M;
    unsigned long long Y = MM + 2;
    int k = floor_log2_ull(Y);

    unsigned long long p2 = 1ULL << k;
    unsigned long long start = p2 - 2;
    unsigned long long L = MM - start; // 0 <= L < 2^k

    long long res = prefBeforeArr[k];

    // Partial interval: N = start + x, 0 <= x <= L.
    // g(start + x) = (k + 1) + min(g(x), 2^k - x + 1), for x >= 1.
    long long base = ((long long)((L + 1) % MOD)) * ((k + 1) % MOD) % MOD;

    long long partial;
    if (L == 0) {
        partial = base;
    } else {
        long long sumg = (Gpref((long long)L) - 2) % MOD;
        if (sumg < 0) sumg += MOD;

        unsigned long long dlowULL = p2 - L; // >= 1
        long long corr = 0;

        if (dlowULL <= (unsigned long long)MAXD) {
            int dl = (int)dlowULL;
            unsigned long long maxdULL = p2 - 1;
            int dh = (maxdULL < (unsigned long long)MAXD) ? (int)maxdULL : MAXD;

            if (dh >= dl) {
                corr = corrPref[k][dh];
                if (dl > 1) corr -= corrPref[k][dl - 1];
            }
        }

        long long sumMin = (sumg - corr) % MOD;
        if (sumMin < 0) sumMin += MOD;

        partial = (base + sumMin) % MOD;
    }

    res = (res + partial) % MOD;
    return res;
}

void precompute() {
    corrPref.assign(MAXK + 1, vector<int>(MAXD + 1, 0));

    // Precompute corrections for min(g(x), 2^k - x + 1).
    for (int k = 0; k <= MAXK; ++k) {
        unsigned long long p2 = 1ULL << k;

        for (int d = 1; d <= MAXD; ++d) {
            int cur = corrPref[k][d - 1];

            if (p2 > (unsigned long long)d) {
                unsigned long long x = p2 - d;
                if (x >= 1) {
                    long long gx = gval(x);
                    long long extra = gx - (long long)(d + 1);
                    if (extra > 0) cur += (int)extra;
                }
            }

            corrPref[k][d] = cur;
        }
    }

    // prefBeforeArr[k] = sum of g(N) for all N before interval k starts,
    // including g(0), g(1), and full intervals 2..k-1.
    prefBeforeArr[2] = 6; // g(0) + g(1)

    for (int k = 2; k < MAXK; ++k) {
        unsigned long long p2 = 1ULL << k;

        // Gpref(2^k - 1) = prefBeforeArr[k] + (2k + 6)
        long long gprefPowMinus1 = (prefBeforeArr[k] + (2LL * k + 6)) % MOD;

        // Sum_{x=1}^{2^k-1} g(x)
        long long sumgx = (gprefPowMinus1 - 2) % MOD;
        if (sumgx < 0) sumgx += MOD;

        unsigned long long maxdULL = p2 - 1;
        int dhigh = (maxdULL < (unsigned long long)MAXD) ? (int)maxdULL : MAXD;

        long long corr = corrPref[k][dhigh];

        long long sumMin = (sumgx - corr) % MOD;
        if (sumMin < 0) sumMin += MOD;

        long long p2mod = p2 % MOD;
        long long fullInterval = (p2mod * ((k + 1) % MOD) % MOD + sumMin) % MOD;

        prefBeforeArr[k + 1] = (prefBeforeArr[k] + fullInterval) % MOD;
    }
}

// Returns sum_{i=0}^{n} f(i) modulo MOD.
long long Fpref(long long n) {
    if (n <= 0) return 0;

    long long res = Gpref(n - 1) - (n % MOD);
    res %= MOD;
    if (res < 0) res += MOD;
    return res;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    precompute();

    int t;
    cin >> t;

    while (t--) {
        long long l, r;
        cin >> l >> r;

        long long ans = (Fpref(r) - Fpref(l - 1)) % MOD;
        if (ans < 0) ans += MOD;

        cout << ans << '\n';
    }

    return 0;
}
