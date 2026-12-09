#include <iostream>
#include <vector>
#include <utility>

static const int MOD = 998244353;

// Counts arrays for one test case.
//
// Reverse the array: b[i] = a[n + 1 - i]. Then b is nondecreasing.
// All valid arrays have a[1] = m + 2. The last element is either:
//   - 2: every decreasing step has quotient 1, so every adjacent reversed
//        step satisfies b[i + 1] < 2 * b[i].
//   - 1: there is exactly one transition 1 -> 2 after reversing; all later
//        adjacent steps satisfy the same strict doubling condition.
static int solveCase(int n, int m) {
    const int E = m + 2;

    // dp[v] = number of reversed sequences of current length ending at value v,
    // starting from value 2.
    std::vector<int> dp(E + 1, 0), ndp(E + 1, 0), pref(E + 1, 0);
    dp[2] = 1;

    int strictAnswer = 0;   // last original element is 2
    int specialAnswer = 0;  // last original element is 1, summing suffix lengths

    for (int len = 1; len <= n; ++len) {
        int cnt = dp[E];

        if (len < n) {
            // Put n - len leading ones, then a suffix of length len starting at 2.
            specialAnswer += cnt;
            if (specialAnswer >= MOD) specialAnswer -= MOD;
        } else {
            strictAnswer = cnt;
        }

        if (len == n) break;

        pref[0] = 0;
        int acc = 0;
        for (int i = 1; i <= E; ++i) {
            acc += dp[i];
            if (acc >= MOD) acc -= MOD;
            pref[i] = acc;
        }

        // Transition y -> z is allowed iff y <= z < 2y.
        // Thus next[z] = sum(dp[y]) over floor(z / 2) + 1 <= y <= z.
        for (int z = 1; z <= E; ++z) {
            int low = z / 2 + 1;
            int val = pref[z] - pref[low - 1];
            if (val < 0) val += MOD;
            ndp[z] = val;
        }

        dp.swap(ndp);
    }

    int answer = strictAnswer + specialAnswer;
    if (answer >= MOD) answer -= MOD;
    return answer;
}

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    int t;
    std::cin >> t;
    while (t--) {
        int n, m;
        std::cin >> n >> m;
        std::cout << solveCase(n, m) << '\n';
    }

    return 0;
}
