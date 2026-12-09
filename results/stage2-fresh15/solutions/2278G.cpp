#include <iostream>
#include <vector>
#include <string>

using namespace std;

static const int MOD = 998244353;

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int T;
    cin >> T;

    while (T--) {
        int n;
        cin >> n;

        vector<vector<int>> adj(n + 1);
        for (int i = 0; i < n - 1; ++i) {
            int u, v;
            cin >> u >> v;
            adj[u].push_back(v);
            adj[v].push_back(u);
        }

        string x, y;
        cin >> x >> y;

        vector<int> parent(n + 1, 0);
        vector<int> depth(n + 1, 0);

        vector<int> st;
        st.reserve(n);
        st.push_back(1);

        int maxDepth = 0;

        while (!st.empty()) {
            int v = st.back();
            st.pop_back();

            if (depth[v] > maxDepth) {
                maxDepth = depth[v];
            }

            for (int to : adj[v]) {
                if (to == parent[v]) continue;
                parent[to] = v;
                depth[to] = depth[v] + 1;
                st.push_back(to);
            }
        }

        vector<vector<int>> levels(maxDepth + 1);
        for (int v = 1; v <= n; ++v) {
            levels[depth[v]].push_back(v);
        }

        // carry[v] is the carry into bit depth[v] when adding
        // the already fixed lower bits of the answer to C_v.
        vector<int> carry(n + 1, 0);

        bool ok = true;
        int ans = 0;
        int pow2 = 1;

        for (int d = 0; d <= maxDepth; ++d) {
            int common = -1;

            for (int v : levels[d]) {
                int xv = x[v - 1] - '0';
                int yv = y[v - 1] - '0';
                int neededParity = xv ^ yv;

                int bitValue = neededParity ^ carry[v];

                if (common == -1) {
                    common = bitValue;
                } else if (common != bitValue) {
                    ok = false;
                    break;
                }
            }

            if (!ok) break;

            int mbit = (common == 1 ? 1 : 0);

            if (mbit) {
                ans += pow2;
                if (ans >= MOD) ans -= MOD;
            }

            for (int v : levels[d]) {
                int xv = x[v - 1] - '0';

                for (int to : adj[v]) {
                    if (parent[to] == v) {
                        int sum = carry[v] + xv + mbit;
                        carry[to] = (sum >= 2 ? 1 : 0);
                    }
                }
            }

            pow2 = static_cast<int>((2LL * pow2) % MOD);
        }

        if (!ok) {
            cout << -1 << '\n';
        } else {
            cout << ans << '\n';
        }
    }

    return 0;
}
