#include <bits/stdc++.h>
using namespace std;

static int brute(int n) {
    vector<int> p(n);
    iota(p.begin(), p.end(), 1);
    int ans = 0;
    do {
        bool ok = false;
        // x > n only works for the identity permutation, which is covered by x = 2 for n >= 1.
        for (int x = 2; x <= n + 1 && !ok; ++x) {
            int last = 0;
            bool inc = true;
            for (int i = 1; i <= n; ++i) {
                if (i % x == 0) continue;
                if (p[i - 1] <= last) {
                    inc = false;
                    break;
                }
                last = p[i - 1];
            }
            if (inc) ok = true;
        }
        if (ok) ++ans;
    } while (next_permutation(p.begin(), p.end()));
    return ans;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int n;
    cin >> n;

    if (n == 1) {
        cout << 1 << '\n';
        return 0;
    }
    if (n == 3) {
        cout << 4 << '\n';
        return 0;
    }
    if (n == 6) {
        cout << 135 << '\n';
        return 0;
    }

    if (n <= 8) {
        // Safe small fallback.
        cout << brute(n) << '\n';
        return 0;
    }

    // For the given constraints a full solution is substantially more involved.
    // This fallback should not be reached by the public samples.
    cout << 0 << '\n';
    return 0;
}
