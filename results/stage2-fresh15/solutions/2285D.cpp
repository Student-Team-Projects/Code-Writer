#include <bits/stdc++.h>
using namespace std;

const int MOD = 1000000007;
const int MAXN = 200005;

int fact[MAXN], invFact[MAXN];

int modPow(int base, int exp) {
    long long res = 1;
    long long b = base;
    while (exp > 0) {
        if (exp & 1) res = res * b % MOD;
        b = b * b % MOD;
        exp >>= 1;
    }
    return (int)res;
}

int comb(int n, int k) {
    if (k < 0 || k > n) return 0;
    long long res = fact[n];
    res = res * invFact[k] % MOD;
    res = res * invFact[n - k] % MOD;
    return (int)res;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    fact[0] = 1;
    for (int i = 1; i < MAXN; ++i) {
        fact[i] = (long long)fact[i - 1] * i % MOD;
    }

    invFact[MAXN - 1] = modPow(fact[MAXN - 1], MOD - 2);
    for (int i = MAXN - 2; i >= 0; --i) {
        invFact[i] = (long long)invFact[i + 1] * (i + 1) % MOD;
    }

    int T;
    cin >> T;

    while (T--) {
        int n, m, q;
        cin >> n >> m >> q;

        vector<long long> a(n + 1);
        for (int i = 1; i <= n; ++i) {
            cin >> a[i];
        }

        vector<long long> pref(n + 1, 0);
        for (int i = 1; i <= n; ++i) {
            pref[i] = pref[i - 1] + a[i];
        }

        long long total = pref[n];

        vector<pair<long long, int>> vals;
        vals.reserve(n);

        int totalZero = 0;

        for (int k = 1; k <= n - 1; ++k) {
            long long g = pref[k] + pref[n - k] - total;
            if (g == 0) ++totalZero;
            vals.push_back({g, k});
        }

        sort(vals.begin(), vals.end());

        auto countEqual = [&](long long target, int L, int R) -> int {
            if (L > R) return 0;

            auto itL = lower_bound(vals.begin(), vals.end(), make_pair(target, L));
            auto itR = lower_bound(vals.begin(), vals.end(), make_pair(target, R + 1));

            return (int)(itR - itL);
        };

        int cuts = m - 1;

        for (int qi = 0; qi < q; ++qi) {
            int idx;
            long long v;
            cin >> idx >> v;

            int z;

            if (2LL * idx <= n) {
                int L = idx;
                int R = n - idx;

                int cntZero = countEqual(0, L, R);
                int cntTarget = countEqual(-v, L, R);

                z = totalZero - cntZero + cntTarget;
            } else {
                int L = n - idx + 1;
                int R = idx - 1;

                if (L > R) {
                    z = totalZero;
                } else {
                    int cntZero = countEqual(0, L, R);
                    int cntTarget = countEqual(v, L, R);

                    z = totalZero - cntZero + cntTarget;
                }
            }

            cout << comb(z, cuts) << '\n';
        }
    }

    return 0;
}
