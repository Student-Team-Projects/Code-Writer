#include <iostream>
#include <vector>
#include <string>

using namespace std;

static const int MOD = 998244353;
static const int MAXN = 5000;

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    // bell[n] = number of set partitions of n labeled elements.
    vector<int> bell(MAXN + 1, 0);
    vector<int> stirling(MAXN + 1, 0);

    stirling[0] = 1;
    bell[0] = 1;

    for (int n = 1; n <= MAXN; ++n) {
        for (int k = n; k >= 1; --k) {
            long long value = stirling[k - 1] + 1LL * k * stirling[k];
            stirling[k] = static_cast<int>(value % MOD);
        }
        stirling[0] = 0;

        long long sum = 0;
        for (int k = 0; k <= n; ++k) {
            sum += stirling[k];
        }
        bell[n] = static_cast<int>(sum % MOD);
    }

    // g[m] = number of compositions of m using parts 2 and 3.
    vector<int> g(MAXN + 1, 0);
    g[0] = 1;
    if (MAXN >= 1) {
        g[1] = 0;
    }

    for (int m = 2; m <= MAXN; ++m) {
        int value = g[m - 2];
        if (m >= 3) {
            value += g[m - 3];
            if (value >= MOD) {
                value -= MOD;
            }
        }
        g[m] = value;
    }

    int t;
    cin >> t;

    while (t--) {
        int n;
        cin >> n;

        string s;
        cin >> s;

        int cnt0 = 0;
        int cnt1 = 0;

        for (char c : s) {
            if (c == '0') {
                ++cnt0;
            } else {
                ++cnt1;
            }
        }

        vector<int> len;
        vector<int> ch;
        len.reserve(n);
        ch.reserve(n);

        for (int i = 0; i < n;) {
            int j = i;
            while (j < n && s[j] == s[i]) {
                ++j;
            }

            len.push_back(j - i);
            ch.push_back(s[i] - '0');
            i = j;
        }

        const int runs = static_cast<int>(len.size());

        int used0 = 0;
        int used1 = 0;
        long long ways = 1;

        if (runs > 1) {
            // Process maximal blocks of runs of length 1.
            int i = 0;
            while (i < runs) {
                if (len[i] != 1) {
                    ++i;
                    continue;
                }

                int j = i;
                while (j + 1 < runs && len[j + 1] == 1) {
                    ++j;
                }

                int blockLen = j - i + 1;
                bool hasLeftLong = (i > 0);
                bool hasRightLong = (j + 1 < runs);

                int componentLen = blockLen;
                if (hasLeftLong) {
                    ++componentLen;
                }
                if (hasRightLong) {
                    ++componentLen;
                }

                ways = ways * g[componentLen] % MOD;

                for (int k = i; k <= j; ++k) {
                    if (ch[k] == 0) {
                        ++used0;
                    } else {
                        ++used1;
                    }
                }

                if (hasLeftLong) {
                    if (ch[i - 1] == 0) {
                        ++used0;
                    } else {
                        ++used1;
                    }
                }

                if (hasRightLong) {
                    if (ch[j + 1] == 0) {
                        ++used0;
                    } else {
                        ++used1;
                    }
                }

                i = j + 1;
            }

            // Boundaries between two long runs form independent mixed pairs.
            // g[2] = 1, so ways does not change here.
            for (int k = 0; k + 1 < runs; ++k) {
                if (len[k] > 1 && len[k + 1] > 1) {
                    if (ch[k] == 0) {
                        ++used0;
                    } else {
                        ++used1;
                    }

                    if (ch[k + 1] == 0) {
                        ++used0;
                    } else {
                        ++used1;
                    }
                }
            }
        }

        int leftover0 = cnt0 - used0;
        int leftover1 = cnt1 - used1;

        long long answerWays = ways * bell[leftover0] % MOD;
        answerWays = answerWays * bell[leftover1] % MOD;

        int maxCost = n + used0 + used1;

        cout << maxCost << ' ' << answerWays << '\n';
    }

    return 0;
}
