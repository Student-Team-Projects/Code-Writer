#include <bits/stdc++.h>
using namespace std;

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int T;
    cin >> T;

    while (T--) {
        int n, x, y;
        cin >> n >> x >> y;
        --x;
        --y;

        vector<vector<int>> adj(n);
        for (int i = 0; i < n - 1; ++i) {
            int u, v;
            cin >> u >> v;
            --u;
            --v;
            adj[u].push_back(v);
            adj[v].push_back(u);
        }

        // If x and y are adjacent, the initial two zero vertices form one
        // connected zero component. For a single zero component, the value is
        // just the parity of the number of uncolored vertices.
        bool adjacent = false;
        for (int v : adj[x]) {
            if (v == y) {
                adjacent = true;
                break;
            }
        }

        if (adjacent) {
            cout << ((n - 2) & 1) << '\n';
            continue;
        }

        // Find the unique path x -> y.
        vector<int> parent(n, -1);
        vector<int> bfs;
        bfs.reserve(n);
        bfs.push_back(x);
        parent[x] = x;

        for (size_t i = 0; i < bfs.size(); ++i) {
            int u = bfs[i];
            if (u == y) break;
            for (int v : adj[u]) {
                if (parent[v] == -1) {
                    parent[v] = u;
                    bfs.push_back(v);
                }
            }
        }

        vector<int> path;
        for (int v = y; v != x; v = parent[v]) {
            path.push_back(v);
        }
        path.push_back(x);
        reverse(path.begin(), path.end());

        vector<unsigned char> onPath(n, 0);
        for (int v : path) onPath[v] = 1;

        int L = static_cast<int>(path.size()) - 2; // internal vertices on x-y path
        vector<int> w(L, 0);

        vector<unsigned char> visited(n, 0);

        auto count_component = [&](int start) -> int {
            int cnt = 0;
            vector<int> st;
            st.push_back(start);
            visited[start] = 1;

            while (!st.empty()) {
                int u = st.back();
                st.pop_back();
                ++cnt;

                for (int v : adj[u]) {
                    if (onPath[v] || visited[v]) continue;
                    visited[v] = 1;
                    st.push_back(v);
                }
            }
            return cnt;
        };

        // Off-path subtrees attached to internal vertices of the x-y path.
        for (int i = 1; i <= L; ++i) {
            int p = path[i];
            int sz = 0;

            for (int v : adj[p]) {
                if (onPath[v] || visited[v]) continue;
                sz += count_component(v);
            }

            w[i - 1] = (sz & 1);
        }

        // Components attached only to x or only to y are independent
        // single-root components. Only their total size parity matters.
        int sideParity = 0;

        for (int v : adj[x]) {
            if (onPath[v] || visited[v]) continue;
            int sz = count_component(v);
            sideParity ^= (sz & 1);
        }

        for (int v : adj[y]) {
            if (onPath[v] || visited[v]) continue;
            int sz = count_component(v);
            sideParity ^= (sz & 1);
        }

        // DP on the weighted path between x and y.
        // Value is 0/1. For an interval [l,r], the only useful winning moves
        // are coloring l or coloring r, because any interior vertex has zero
        // zero-neighbours and therefore scores no point.
        int mainValue = 0;

        if (L == 1) {
            mainValue = 0;
        } else if (L > 1) {
            vector<unsigned char> prev(L, 0), cur(L, 0);

            // prev[l] stores the value for the interval [l, l+len-2].
            for (int len = 2; len <= L; ++len) {
                for (int l = 0; l + len - 1 < L; ++l) {
                    int r = l + len - 1;

                    bool win = false;

                    // Color the left endpoint l.
                    // The next interval is [l+1, r], and if w[l]=1 a free
                    // scoring token appears at l.
                    if (prev[l + 1] == w[l]) win = true;

                    // Color the right endpoint r.
                    if (prev[l] == w[r]) win = true;

                    cur[l] = win ? 1 : 0;
                }
                prev.swap(cur);
            }

            mainValue = prev[0];
        }

        int answer = mainValue ^ sideParity;
        cout << answer << '\n';
    }

    return 0;
}
