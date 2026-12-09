#include <iostream>
#include <vector>

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    const int MOD = 998244353;

    int T;
    std::cin >> T;

    while (T--) {
        int n;
        std::cin >> n;

        std::vector<int> a(n);
        for (int i = 0; i < n; ++i) {
            std::cin >> a[i];
        }

        int maxA = a.back();

        std::vector<char> present(maxA + 1, 0);
        for (int v : a) {
            present[v] = 1;
        }

        // mask stores the selected bits at positions p-3, p-2, p-1:
        // bit 0 = p-3, bit 1 = p-2, bit 2 = p-1.
        // bad = number of already finalized unstable elements, capped at 2.
        int dp[8][3] = {};
        dp[0][0] = 1;

        for (int p = 1; p <= maxA + 3; ++p) {
            int ndp[8][3] = {};

            bool canTake = (p <= maxA && present[p]);

            for (int mask = 0; mask < 8; ++mask) {
                int b0 = mask & 1;
                int b1 = (mask >> 1) & 1;
                int b2 = (mask >> 2) & 1;

                for (int bad = 0; bad < 3; ++bad) {
                    int ways = dp[mask][bad];
                    if (ways == 0) continue;

                    for (int take = 0; take <= 1; ++take) {
                        if (take && !canTake) continue;

                        // Finalize element x = p - 3, if it was selected.
                        int cnt = b1 + b2 + take; // selected among x+1, x+2, x+3
                        int nbad = bad;
                        if (b0 && cnt != 2) {
                            ++nbad;
                        }

                        if (nbad > 2) continue;

                        int nmask = (mask >> 1) | (take << 2);
                        int &dest = ndp[nmask][nbad];
                        dest += ways;
                        if (dest >= MOD) dest -= MOD;
                    }
                }
            }

            for (int mask = 0; mask < 8; ++mask) {
                for (int bad = 0; bad < 3; ++bad) {
                    dp[mask][bad] = ndp[mask][bad];
                }
            }
        }

        int total = 0;
        for (int mask = 0; mask < 8; ++mask) {
            for (int bad = 0; bad < 3; ++bad) {
                total += dp[mask][bad];
                if (total >= MOD) total -= MOD;
            }
        }

        // Remove the empty subset.
        int ans = total - 1;
        if (ans < 0) ans += MOD;

        std::cout << ans << '\n';
    }

    return 0;
}
