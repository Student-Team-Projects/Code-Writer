#include <bits/stdc++.h>

using namespace std;

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int t;
    cin >> t;

    while (t--) {
        int n;
        long long L;
        cin >> n >> L;

        vector<long long> a(n);
        long long total = 0;

        for (long long &x : a) {
            cin >> x;
            total += x;
        }

        sort(a.begin(), a.end());

        long long A = a.back();

        // Maximum possible second-largest value C must satisfy C * C < L.
        long long R = static_cast<long long>(
            sqrt(static_cast<long double>(L - 1))
        );

        while ((R + 1) * (R + 1) < L) {
            ++R;
        }
        while (R * R >= L) {
            --R;
        }

        // C = 0: keep one maximum element, set all others to 0.
        long long bestSum = A;

        long long pref = 0;
        int idx = 0;

        for (long long C = 1; C <= R; ++C) {
            while (idx < n && a[idx] < C) {
                pref += a[idx];
                ++idx;
            }

            // sum of min(a[i], C)
            long long base = pref + C * static_cast<long long>(n - idx);

            long long limit = (L - 1) / C;
            long long special = min(A, limit);

            long long candidate = base;
            if (special > C) {
                candidate += special - C;
            }

            bestSum = max(bestSum, candidate);
        }

        cout << total - bestSum << '\n';
    }

    return 0;
}
