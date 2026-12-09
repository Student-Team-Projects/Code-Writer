#include <iostream>
#include <vector>

using namespace std;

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

        vector<int> parent(n + 1, 0);
        vector<int> order;
        order.reserve(n);

        vector<int> stack;
        stack.reserve(n);
        stack.push_back(1);

        while (!stack.empty()) {
            int u = stack.back();
            stack.pop_back();
            order.push_back(u);

            for (int v : adj[u]) {
                if (v == parent[u]) {
                    continue;
                }
                parent[v] = u;
                stack.push_back(v);
            }
        }

        vector<int> down(n + 1, 0);

        for (int idx = n - 1; idx >= 0; --idx) {
            int u = order[idx];

            if (u == 1) {
                continue;
            }

            int childCount = static_cast<int>(adj[u].size()) - 1;
            int zeroChildren = 0;

            for (int v : adj[u]) {
                if (v == parent[u]) {
                    continue;
                }
                if (down[v] == 0) {
                    ++zeroChildren;
                }
            }

            if (zeroChildren > 0) {
                down[u] = 1;
            } else {
                down[u] = (childCount % 2 == 0) ? 1 : 0;
            }
        }

        vector<int> up(n + 1, 0);
        vector<char> bobWins(n + 1, 0);

        for (int u : order) {
            int zero = 0;

            if (u != 1 && up[u] == 0) {
                ++zero;
            }

            for (int v : adj[u]) {
                if (parent[v] == u) {
                    if (down[v] == 0) {
                        ++zero;
                    }
                }
            }

            int deg = static_cast<int>(adj[u].size());

            if (zero == 0 && deg % 2 == 0) {
                bobWins[u] = 1;
            }

            for (int v : adj[u]) {
                if (parent[v] != u) {
                    continue;
                }

                int zeroOther = zero - (down[v] == 0 ? 1 : 0);

                if (zeroOther > 0) {
                    up[v] = 1;
                } else {
                    up[v] = ((deg - 1) % 2 == 0) ? 1 : 0;
                }
            }
        }

        vector<int> answer;
        for (int i = 1; i <= n; ++i) {
            if (bobWins[i]) {
                answer.push_back(i);
            }
        }

        if (answer.empty()) {
            cout << "Alice\n";
        } else {
            cout << "Bob\n";
            cout << answer.size() << '\n';

            for (size_t i = 0; i < answer.size(); ++i) {
                if (i > 0) {
                    cout << ' ';
                }
                cout << answer[i];
            }
            cout << '\n';
        }
    }

    return 0;
}
