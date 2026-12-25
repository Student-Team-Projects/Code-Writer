#include <iostream>
#include <vector>
#include <algorithm>
#include <queue>

using namespace std;

struct Segment {
    int weight;
    int length;
    int node;

    bool operator<(const Segment& other) const {
        if (weight != other.weight) return weight < other.weight;
        return node < other.node;
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int testCount;
    cin >> testCount;

    while (testCount--) {
        int n;
        cin >> n;

        vector<int> color(n + 1);
        vector<int> targetSize(n + 1);

        for (int i = 1; i <= n; ++i) cin >> color[i];
        for (int i = 1; i <= n; ++i) cin >> targetSize[i];

        vector<vector<int>> graph(n + 1);
        for (int i = 0; i < n - 1; ++i) {
            int u, v;
            cin >> u >> v;
            graph[u].push_back(v);
            graph[v].push_back(u);
        }

        int LOG = 1;
        while ((1 << LOG) <= n) ++LOG;

        vector<vector<int>> up(LOG, vector<int>(n + 1, 0));
        vector<int> parent(n + 1, 0);
        vector<int> depth(n + 1, 0);
        vector<int> tin(n + 1, 0);
        vector<int> tout(n + 1, 0);
        vector<int> iteratorIndex(n + 1, 0);
        vector<int> order;
        order.reserve(n);

        // Iterative DFS to avoid recursion depth issues.
        vector<int> dfsStack;
        dfsStack.reserve(n);

        int timer = 0;
        int root = 1;
        parent[root] = root;
        tin[root] = timer++;
        order.push_back(root);
        dfsStack.push_back(root);

        while (!dfsStack.empty()) {
            int v = dfsStack.back();

            if (iteratorIndex[v] < static_cast<int>(graph[v].size())) {
                int u = graph[v][iteratorIndex[v]++];
                if (u == parent[v]) continue;

                parent[u] = v;
                depth[u] = depth[v] + 1;
                tin[u] = timer++;
                order.push_back(u);
                dfsStack.push_back(u);
            } else {
                tout[v] = timer - 1;
                dfsStack.pop_back();
            }
        }

        for (int v = 1; v <= n; ++v) up[0][v] = parent[v];
        for (int j = 1; j < LOG; ++j) {
            for (int v = 1; v <= n; ++v) {
                up[j][v] = up[j - 1][up[j - 1][v]];
            }
        }

        auto isAncestor = [&](int u, int v) -> bool {
            return tin[u] <= tin[v] && tout[v] <= tout[u];
        };

        auto lca = [&](int u, int v) -> int {
            if (isAncestor(u, v)) return u;
            if (isAncestor(v, u)) return v;

            for (int j = LOG - 1; j >= 0; --j) {
                int candidate = up[j][u];
                if (!isAncestor(candidate, v)) u = candidate;
            }
            return up[0][u];
        };

        // Vertices are appended in DFS preorder, so every color list is sorted by tin.
        vector<vector<int>> verticesByColor(n + 1);
        for (int i = 0; i < n; ++i) {
            int v = order[i];
            verticesByColor[color[v]].push_back(v);
        }

        vector<long long> answer(n + 1, -1);

        for (int c = 1; c <= n; ++c) {
            const vector<int>& marks = verticesByColor[c];
            int m = static_cast<int>(marks.size());

            if (m == 0) continue;

            if (m == 1) {
                answer[c] = 0;
                continue;
            }

            if (m == 2) {
                int a = marks[0];
                int b = marks[1];
                int common = lca(a, b);
                int distance = depth[a] + depth[b] - 2 * depth[common];

                if (targetSize[c] == 1) {
                    answer[c] = distance;
                } else {
                    answer[c] = static_cast<long long>(distance) - 1;
                }
                continue;
            }

            // Build the virtual tree of all vertices of this color.
            vector<int> nodes;
            nodes.reserve(2 * m);

            for (int i = 0; i < m; ++i) nodes.push_back(marks[i]);
            for (int i = 1; i < m; ++i) {
                nodes.push_back(lca(marks[i - 1], marks[i]));
            }

            sort(nodes.begin(), nodes.end(), [&](int a, int b) {
                return tin[a] < tin[b];
            });
            nodes.erase(unique(nodes.begin(), nodes.end()), nodes.end());

            int sz = static_cast<int>(nodes.size());

            // Flattened adjacency list for the virtual tree.
            vector<int> head(sz, -1);
            vector<int> to;
            vector<int> nextEdge;
            vector<int> edgeLength;

            to.reserve(2 * (sz - 1));
            nextEdge.reserve(2 * (sz - 1));
            edgeLength.reserve(2 * (sz - 1));

            auto addEdge = [&](int a, int b, int edge_len) {
                int id = static_cast<int>(to.size());
                to.push_back(b);
                edgeLength.push_back(edge_len);
                nextEdge.push_back(head[a]);
                head[a] = id;

                id = static_cast<int>(to.size());
                to.push_back(a);
                edgeLength.push_back(edge_len);
                nextEdge.push_back(head[b]);
                head[b] = id;
            };

            vector<int> virtualParent(sz, -1);
            vector<int> stackVT;
            stackVT.reserve(sz);
            stackVT.push_back(0);

            for (int i = 1; i < sz; ++i) {
                while (!isAncestor(nodes[stackVT.back()], nodes[i])) {
                    stackVT.pop_back();
                }

                int p = stackVT.back();
                virtualParent[i] = p;
                addEdge(i, p, depth[nodes[i]] - depth[nodes[p]]);
                stackVT.push_back(i);
            }

            // Count marked vertices in each virtual subtree under the global root.
            vector<int> subtreeCount(sz, 0);
            for (int i = 0; i < sz; ++i) {
                if (color[nodes[i]] == c) subtreeCount[i] = 1;
            }
            for (int i = sz - 1; i >= 1; --i) {
                subtreeCount[virtualParent[i]] += subtreeCount[i];
            }

            // Find a weighted median of the marked vertices.
            int medianNode = 0;
            while (true) {
                int heavyChild = -1;

                for (int e = head[medianNode]; e != -1; e = nextEdge[e]) {
                    int neighbor = to[e];
                    if (virtualParent[neighbor] == medianNode &&
                        2 * subtreeCount[neighbor] > m) {
                        heavyChild = neighbor;
                        break;
                    }
                }

                if (heavyChild == -1) break;
                medianNode = heavyChild;
            }

            // Reroot the virtual tree at the median.
            vector<int> parentFromMedian(sz, -1);
            vector<int> lengthFromMedian(sz, 0);
            vector<int> traversalOrder;
            traversalOrder.reserve(sz);

            vector<int> stackReroot;
            stackReroot.reserve(sz);
            stackReroot.push_back(medianNode);
            parentFromMedian[medianNode] = medianNode;

            while (!stackReroot.empty()) {
                int v = stackReroot.back();
                stackReroot.pop_back();
                traversalOrder.push_back(v);

                for (int e = head[v]; e != -1; e = nextEdge[e]) {
                    int neighbor = to[e];
                    if (neighbor == parentFromMedian[v]) continue;

                    parentFromMedian[neighbor] = v;
                    lengthFromMedian[neighbor] = edgeLength[e];
                    stackReroot.push_back(neighbor);
                }
            }

            vector<int> countFromMedian(sz, 0);
            for (int i = 0; i < sz; ++i) {
                if (color[nodes[i]] == c) countFromMedian[i] = 1;
            }

            long long baseCost = 0;
            for (int i = sz - 1; i >= 0; --i) {
                int v = traversalOrder[i];
                if (v == medianNode) continue;

                int p = parentFromMedian[v];
                countFromMedian[p] += countFromMedian[v];
                baseCost += 1LL * countFromMedian[v] * lengthFromMedian[v];
            }

            // Select the k-1 vertices with maximum marginal reductions.
            int need = targetSize[c] - 1;
            long long reduction = 0;

            if (need > 0) {
                priority_queue<Segment> pq;

                for (int e = head[medianNode]; e != -1; e = nextEdge[e]) {
                    int neighbor = to[e];
                    if (parentFromMedian[neighbor] == medianNode) {
                        pq.push({countFromMedian[neighbor],
                                 lengthFromMedian[neighbor],
                                 neighbor});
                    }
                }

                while (need > 0) {
                    Segment current = pq.top();
                    pq.pop();

                    int take = (need < current.length ? need : current.length);
                    reduction += 1LL * take * current.weight;
                    need -= take;

                    if (need > 0) {
                        int v = current.node;

                        for (int e = head[v]; e != -1; e = nextEdge[e]) {
                            int neighbor = to[e];
                            if (parentFromMedian[neighbor] == v) {
                                pq.push({countFromMedian[neighbor],
                                         lengthFromMedian[neighbor],
                                         neighbor});
                            }
                        }
                    }
                }
            }

            answer[c] = baseCost - reduction;
        }

        for (int c = 1; c <= n; ++c) {
            if (c > 1) cout << ' ';
            cout << answer[c];
        }
        cout << '\n';
    }

    return 0;
}
