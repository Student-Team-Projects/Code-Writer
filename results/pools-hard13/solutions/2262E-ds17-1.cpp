#include <iostream>
#include <vector>
#include <algorithm>

using namespace std;

using int64 = long long;

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int T;
    cin >> T;

    const int64 LIM = (1LL << 62);

    while (T--) {
        int n;
        int64 M;
        cin >> n >> M;

        // Modular inverses up to n + 1.
        vector<int64> inv(n + 2, 0);
        inv[1] = 1;
        for (int i = 2; i <= n + 1; ++i) {
            inv[i] = M - (M / i) * inv[M % i] % M;
            if (inv[i] >= M) inv[i] -= M;
        }

        // Catalan numbers and A(q) = sum C_i^2 q^i.
        vector<int64> cat(n + 1, 0), A(n + 1, 0);
        cat[0] = 1;
        A[0] = 1;
        for (int i = 1; i <= n; ++i) {
            int64 factor = (2LL * (2LL * i - 1)) % M;
            cat[i] = cat[i - 1] * factor % M * inv[i + 1] % M;
            A[i] = cat[i] * cat[i] % M;
        }

        // c[j] = C(2n, j)
        vector<int64> c(n + 1, 0);
        c[0] = 1;
        for (int j = 1; j <= n; ++j) {
            c[j] = c[j - 1] * (2LL * n - j + 1) % M * inv[j] % M;
        }

        // D(q) = q A(q)
        vector<int64> D(n, 0);
        for (int i = 1; i < n; ++i) {
            D[i] = A[i - 1];
        }

        // A'(q)
        vector<int64> Aprime(n, 0);
        for (int i = 0; i < n; ++i) {
            Aprime[i] = (i + 1LL) % M * A[i + 1] % M;
        }

        // C(q) = A(q) D'(q), up to degree n-1.
        vector<int64> Ccoef(n, 0);
        for (int t = 0; t < n; ++t) {
            int64 acc = 0;
            for (int i = 0; i <= t; ++i) {
                int k = t - i;
                int64 dprime = (k + 1LL) % M * A[k] % M;
                acc += A[i] * dprime;
                if (acc >= LIM) acc %= M;
            }
            Ccoef[t] = acc % M;
        }

        // b[j] is the coefficient of y^j in B(y) = F(1 + y).
        vector<int64> b(n + 1, 0);
        b[0] = A[n];

        vector<int64> prev(n, 0), cur(n, 0);
        prev[0] = 1;

        for (int j = 1; j <= n; ++j) {
            fill(cur.begin(), cur.end(), 0);

            // cur = D^j, truncated to degree n-1.
            for (int t = j; t < n; ++t) {
                int64 acc = 0;
                int iMax = t - (j - 1);
                if (iMax > t) iMax = t;

                for (int i = 1; i <= iMax; ++i) {
                    acc += D[i] * prev[t - i];
                    if (acc >= LIM) acc %= M;
                }
                cur[t] = acc % M;
            }

            // coeff of q^(n-1) in A'(q) D(q)^j
            int64 accA = 0;
            for (int i = 0; i < n; ++i) {
                accA += Aprime[i] * cur[n - 1 - i];
                if (accA >= LIM) accA %= M;
            }
            int64 termA = accA % M;

            // coeff of q^(n-1) in A(q) D'(q) D(q)^(j-1)
            int64 accC = 0;
            for (int i = 0; i < n; ++i) {
                accC += Ccoef[i] * prev[n - 1 - i];
                if (accC >= LIM) accC %= M;
            }
            int64 termC = accC % M;

            int64 cj = c[j];
            int64 cjm1 = c[j - 1];

            int64 bracket = (((cj + cjm1) % M) * termA + cjm1 * termC) % M;
            b[j] = bracket * inv[n] % M;

            prev.swap(cur);
        }

        // F(x) = B(x - 1). Recover coefficients of x^k.
        vector<int64> ans(n + 1, 0);
        for (int j = 0; j <= n; ++j) {
            int64 comb = 1;
            for (int k = 0; k <= j; ++k) {
                int64 term = b[j] * comb % M;

                if ((j - k) & 1) {
                    ans[k] -= term;
                    if (ans[k] < 0) ans[k] += M;
                } else {
                    ans[k] += term;
                    if (ans[k] >= M) ans[k] -= M;
                }

                if (k < j) {
                    comb = comb * (j - k) % M * inv[k + 1] % M;
                }
            }
        }

        for (int k = 0; k <= n; ++k) {
            if (k) cout << ' ';
            cout << ans[k];
        }
        cout << '\n';
    }

    return 0;
}
