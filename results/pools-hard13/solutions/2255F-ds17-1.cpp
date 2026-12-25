#include <bits/stdc++.h>
using namespace std;

static const int MOD = 998244353;
static const int PRIMITIVE_ROOT = 3;
static const int MAXN = 200005;
static const int MAXLOG = 22;

int fact[MAXN];
int invfact[MAXN];
int invnum[MAXN];
int wlenFwd[MAXLOG];
int wlenInv[MAXLOG];

int mod_pow(int a, long long e) {
    long long res = 1;
    long long base = a;
    while (e > 0) {
        if (e & 1LL) res = res * base % MOD;
        base = base * base % MOD;
        e >>= 1LL;
    }
    return (int)res;
}

void precompute() {
    fact[0] = 1;
    for (int i = 1; i < MAXN; ++i) {
        fact[i] = (int)((long long)fact[i - 1] * i % MOD);
    }

    invfact[MAXN - 1] = mod_pow(fact[MAXN - 1], MOD - 2);
    for (int i = MAXN - 2; i >= 0; --i) {
        invfact[i] = (int)((long long)invfact[i + 1] * (i + 1) % MOD);
    }

    invnum[1] = 1;
    for (int i = 2; i < MAXN; ++i) {
        invnum[i] = MOD - (int)((long long)(MOD / i) * invnum[MOD % i] % MOD);
    }

    for (int level = 1; level < MAXLOG; ++level) {
        int len = 1 << level;
        wlenFwd[level] = mod_pow(PRIMITIVE_ROOT, (MOD - 1) / len);
        wlenInv[level] = mod_pow(wlenFwd[level], MOD - 2);
    }
}

void ntt(vector<int>& a, bool invert) {
    int n = (int)a.size();

    for (int i = 1, j = 0; i < n; ++i) {
        int bit = n >> 1;
        while (j & bit) {
            j ^= bit;
            bit >>= 1;
        }
        j ^= bit;
        if (i < j) swap(a[i], a[j]);
    }

    for (int len = 2, level = 1; len <= n; len <<= 1, ++level) {
        int wlen = invert ? wlenInv[level] : wlenFwd[level];
        int half = len >> 1;

        for (int i = 0; i < n; i += len) {
            long long w = 1;
            for (int j = 0; j < half; ++j) {
                int u = a[i + j];
                int v = (int)(w * a[i + j + half] % MOD);

                int x = u + v;
                if (x >= MOD) x -= MOD;

                int y = u - v;
                if (y < 0) y += MOD;

                a[i + j] = x;
                a[i + j + half] = y;

                w = w * wlen % MOD;
            }
        }
    }

    if (invert) {
        int invn = mod_pow(n, MOD - 2);
        for (int& x : a) {
            x = (int)((long long)x * invn % MOD);
        }
    }
}

vector<int> convolution(vector<int> a, vector<int> b) {
    int n1 = (int)a.size();
    int n2 = (int)b.size();

    if (n1 == 0 || n2 == 0) return {};

    if (1LL * n1 * n2 <= 4096) {
        vector<int> res(n1 + n2 - 1, 0);

        for (int i = 0; i < n1; ++i) {
            if (a[i] == 0) continue;
            long long ai = a[i];

            for (int j = 0; j < n2; ++j) {
                res[i + j] = (int)((res[i + j] + ai * b[j]) % MOD);
            }
        }

        return res;
    }

    int need = n1 + n2 - 1;
    int n = 1;
    while (n < need) n <<= 1;

    a.resize(n);
    b.resize(n);

    ntt(a, false);
    ntt(b, false);

    for (int i = 0; i < n; ++i) {
        a[i] = (int)((long long)a[i] * b[i] % MOD);
    }

    ntt(a, true);
    a.resize(need);

    return a;
}

vector<int> buildPoly(const vector<int>& vals, int l, int r) {
    if (l >= r) {
        return {1};
    }

    if (r - l == 1) {
        return {1, vals[l]};
    }

    int mid = (l + r) >> 1;
    vector<int> left = buildPoly(vals, l, mid);
    vector<int> right = buildPoly(vals, mid, r);

    return convolution(std::move(left), std::move(right));
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    precompute();

    int t;
    cin >> t;

    while (t--) {
        int n;
        cin >> n;

        vector<int> vals;
        vals.reserve(n);

        for (int i = 0; i < n; ++i) {
            int x;
            cin >> x;
            if (x != 0) vals.push_back(x);
        }

        int nonzeroCount = (int)vals.size();

        if (2 * nonzeroCount < n) {
            cout << 0 << '\n';
            continue;
        }

        vector<int> p = buildPoly(vals, 0, nonzeroCount);
        p.resize(n + 1, 0);

        vector<int> r(n + 1);
        vector<int> s(n + 1);

        for (int i = 0; i <= n; ++i) {
            r[i] = (int)((long long)p[i] * p[n - i] % MOD * fact[n - i] % MOD);

            int cur = invfact[i];
            if ((i & 1) && cur != 0) cur = MOD - cur;
            s[i] = cur;
        }

        vector<int> conv = convolution(std::move(r), std::move(s));

        vector<int> q(n + 1);
        for (int k = 0; k <= n; ++k) {
            q[k] = (int)((long long)conv[k] * invfact[n - k] % MOD);
        }

        long long sumD = 0;

        for (int k = 0; k <= n; ++k) {
            sumD += (long long)q[k] * invnum[k + 1] % MOD;
            if (sumD >= MOD) sumD -= MOD;
        }

        long long prevH = 0;

        for (int rIndex = 0; rIndex <= n - 2; ++rIndex) {
            long long val = (long long)(rIndex + 1) * q[rIndex + 1] % MOD;
            long long h = (val + 2LL * prevH) % MOD;
            prevH = h;

            long long term = 2LL * h % MOD;
            term = term * invnum[rIndex + 2] % MOD;
            term = term * invnum[rIndex + 3] % MOD;

            sumD += term;
            if (sumD >= MOD) sumD -= MOD;
        }

        long long answer = 2LL * fact[n - 1] % MOD;
        answer = answer * sumD % MOD;

        cout << answer << '\n';
    }

    return 0;
}
