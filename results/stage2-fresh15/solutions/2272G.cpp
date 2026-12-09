#include <iostream>
#include <vector>
#include <algorithm>
#include <numeric>
#include <utility>
using namespace std;

struct RollbackDSU {
    vector<int> parent;
    vector<int> sz;
    vector<pair<int, int>> history;
    int comps;

    explicit RollbackDSU(int n = 0) {
        if (n > 0) init(n);
    }

    void init(int n) {
        parent.resize(n);
        sz.assign(n, 1);
        iota(parent.begin(), parent.end(), 0);
        history.clear();
        comps = n;
    }

    int find_root(int x) {
        while (parent[x] != x) x = parent[x];
        return x;
    }

    void unite(int a, int b) {
        a = find_root(a);
        b = find_root(b);
        if (a == b) return;

        if (sz[a] < sz[b]) swap(a, b);

        parent[b] = a;
        sz[a] += sz[b];
        --comps;
        history.push_back({b, a});
    }

    int snapshot() const {
        return static_cast<int>(history.size());
    }

    void rollback(int snap) {
        while (static_cast<int>(history.size()) > snap) {
            int b = history.back().first;
            int a = history.back().second;
            history.pop_back();

            sz[a] -= sz[b];
            parent[b] = b;
            ++comps;
        }
    }
};

struct Edge {
    int u;
    int v;
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int T;
    cin >> T;

    while (T--) {
        int n, m, q;
        cin >> n >> m >> q;

        int vertex_count = n + 1;

        int base = 1;
        while (base < q + 1) base <<= 1;

        vector<vector<Edge>> seg(2 * base);

        vector<int> cur_u(m + 1);
        vector<int> cur_v(m + 1);
        vector<int> start_time(m + 1, 0);

        for (int i = 1; i <= m; ++i) {
            int l, r;
            cin >> l >> r;
            cur_u[i] = l - 1;
            cur_v[i] = r;
        }

        auto add_interval = [&](int left, int right, int u, int v) {
            if (left > right) return;

            int l = left + base;
            int r = right + base + 1;
            Edge e{u, v};

            while (l < r) {
                if (l & 1) seg[l++].push_back(e);
                if (r & 1) seg[--r].push_back(e);
                l >>= 1;
                r >>= 1;
            }
        };

        for (int time = 1; time <= q; ++time) {
            int p, l, r;
            cin >> p >> l >> r;

            add_interval(start_time[p], time - 1, cur_u[p], cur_v[p]);

            cur_u[p] = l - 1;
            cur_v[p] = r;
            start_time[p] = time;
        }

        for (int i = 1; i <= m; ++i) {
            add_interval(start_time[i], q, cur_u[i], cur_v[i]);
        }

        RollbackDSU dsu(vertex_count);
        vector<int> answer(q + 1, 0);

        auto dfs = [&](auto&& self, int node) -> void {
            int snap = dsu.snapshot();

            for (const Edge& e : seg[node]) {
                dsu.unite(e.u, e.v);
            }

            if (node >= base) {
                int time = node - base;
                if (time <= q) {
                    answer[time] = vertex_count - dsu.comps;
                }
            } else {
                self(self, node << 1);
                self(self, (node << 1) | 1);
            }

            dsu.rollback(snap);
        };

        dfs(dfs, 1);

        for (int time = 0; time <= q; ++time) {
            cout << answer[time] << '\n';
        }
    }

    return 0;
}
