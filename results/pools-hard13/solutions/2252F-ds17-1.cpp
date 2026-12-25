#include <bits/stdc++.h>
using namespace std;

struct HeapEntry {
    long long weight;
    int vertex;
    int version;
};

struct HeapCmp {
    bool operator()(const HeapEntry& a, const HeapEntry& b) const {
        if (a.weight != b.weight) return a.weight > b.weight;
        return a.vertex > b.vertex;
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int T;
    cin >> T;

    while (T--) {
        int n;
        cin >> n;

        vector<int> color(n + 1);
        for (int i = 1; i <= n; ++i) cin >> color[i];

        vector<int> karr(n + 1);
        for (int i = 1; i <= n; ++i) cin >> karr[i];

        vector<vector<int>> tree(n + 1);
        for (int i = 0; i < n - 1; ++i) {
            int u, v;
            cin >> u >> v;
            tree[u].push_back(v);
            tree[v].push_back(u);
        }

        vector<vector<int>> colVertices(n + 1);
        for (int v = 1; v <= n; ++v) {
            colVertices[color[v]].push_back(v);
        }

        vector<int> tin(n + 1), tout(n + 1), depth(n + 1);
        int LOG = 1;
        while ((1 << LOG) <= n) ++LOG;

        vector<vector<int>> up(LOG, vector<int>(n + 1, 0));
        int timer = 0;

        // Iterative DFS for Euler order, depths and binary lifting table.
        vector<int> ptr(n + 1, 0), st;
        st.reserve(n);
        tin[1] = ++timer;
        st.push_back(1);

        while (!st.empty()) {
            int v = st.back();
            if (ptr[v] < (int)tree[v].size()) {
                int u = tree[v][ptr[v]++];
                if (u == up[0][v]) continue;

                up[0][u] = v;
                for (int j = 1; j < LOG; ++j) {
                    up[j][u] = up[j - 1][up[j - 1][u]];
                }

                depth[u] = depth[v] + 1;
                tin[u] = ++timer;
                st.push_back(u);
            } else {
                tout[v] = timer;
                st.pop_back();
            }
        }

        auto isAncestor = [&](int u, int v) -> bool {
            return tin[u] <= tin[v] && tout[v] <= tout[u];
        };

        auto getLca = [&](int u, int v) -> int {
            if (isAncestor(u, v)) return u;
            if (isAncestor(v, u)) return v;

            for (int j = LOG - 1; j >= 0; --j) {
                int a = up[j][u];
                if (a != 0 && !isAncestor(a, v)) {
                    u = a;
                }
            }
            return up[0][u];
        };

        vector<long long> answer(n + 1, -1);

        for (int c = 1; c <= n; ++c) {
            vector<int>& vertices = colVertices[c];
            if (vertices.empty()) continue;

            sort(vertices.begin(), vertices.end(), [&](int a, int b) {
                return tin[a] < tin[b];
            });

            int m = (int)vertices.size();

            vector<int> nodes;
            nodes.reserve(2 * m);

            for (int v : vertices) nodes.push_back(v);
            for (int i = 0; i + 1 < m; ++i) {
                nodes.push_back(getLca(vertices[i], vertices[i + 1]));
            }

            sort(nodes.begin(), nodes.end(), [&](int a, int b) {
                return tin[a] < tin[b];
            });
            nodes.erase(unique(nodes.begin(), nodes.end()), nodes.end());

            int V = (int)nodes.size();
            vector<vector<pair<int, int>>> vadj(V);
            vector<int> stackV;
            stackV.reserve(V);

            long long sumLength = 0;

            for (int i = 0; i < V; ++i) {
                int v = nodes[i];

                while (!stackV.empty() && !isAncestor(nodes[stackV.back()], v)) {
                    stackV.pop_back();
                }

                if (!stackV.empty()) {
                    int pidx = stackV.back();
                    int len = depth[v] - depth[nodes[pidx]];

                    vadj[pidx].push_back({i, len});
                    vadj[i].push_back({pidx, len});
                    sumLength += len;
                }

                stackV.push_back(i);
            }

            long long totalVertices = 1 + sumLength;
            long long q = totalVertices - (long long)karr[c];

            long long cost = 0;

            if (q > 0) {
                vector<int> degree(V);
                vector<long long> weight(V);
                vector<int> version(V, 0);
                vector<char> removed(V, 0);

                for (int i = 0; i < V; ++i) {
                    degree[i] = (int)vadj[i].size();
                    weight[i] = (color[nodes[i]] == c ? 1LL : 0LL);
                }

                priority_queue<HeapEntry, vector<HeapEntry>, HeapCmp> pq;

                for (int i = 0; i < V; ++i) {
                    if (degree[i] <= 1) {
                        pq.push({weight[i], i, 0});
                    }
                }

                long long remaining = q;

                while (remaining > 0) {
                    HeapEntry cur;
                    bool found = false;

                    while (!pq.empty()) {
                        cur = pq.top();

                        if (!removed[cur.vertex] &&
                            version[cur.vertex] == cur.version &&
                            weight[cur.vertex] == cur.weight &&
                            degree[cur.vertex] <= 1) {
                            pq.pop();
                            found = true;
                            break;
                        }

                        pq.pop();
                    }

                    if (!found) break;

                    int v = cur.vertex;

                    if (degree[v] == 0) {
                        break;
                    }

                    int neighbor = -1;
                    int len = 0;

                    for (const auto& edge : vadj[v]) {
                        int to = edge.first;
                        if (!removed[to]) {
                            neighbor = to;
                            len = edge.second;
                            break;
                        }
                    }

                    if (neighbor == -1) break;

                    long long w = weight[v];

                    if (remaining < len) {
                        cost += w * remaining;
                        remaining = 0;
                        break;
                    }

                    cost += w * (long long)len;
                    remaining -= len;

                    removed[v] = 1;
                    degree[v] = 0;

                    weight[neighbor] += w;
                    ++version[neighbor];
                    --degree[neighbor];

                    if (!removed[neighbor] && degree[neighbor] <= 1) {
                        pq.push({weight[neighbor], neighbor, version[neighbor]});
                    }
                }
            }

            answer[c] = cost;
        }

        for (int c = 1; c <= n; ++c) {
            if (c > 1) cout << ' ';
            cout << answer[c];
        }
        cout << '\n';
    }

    return 0;
}
