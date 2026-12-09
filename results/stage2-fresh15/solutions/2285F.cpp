#include <bits/stdc++.h>
using namespace std;

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    constexpr int TH = 450;

    int testCases;
    cin >> testCases;

    string output;
    output.reserve(2000000);

    while (testCases--) {
        int n, m, q;
        cin >> n >> m >> q;

        vector<vector<int>> adj(n);
        for (int i = 0; i < m; ++i) {
            int x, y;
            cin >> x >> y;
            --x;
            --y;
            adj[x].push_back(y);
            adj[y].push_back(x);
        }

        vector<int> deg(n);
        for (int i = 0; i < n; ++i) {
            deg[i] = static_cast<int>(adj[i].size());
        }

        vector<int> highIndex(n, -1);
        vector<int> highVertices;
        for (int i = 0; i < n; ++i) {
            if (deg[i] >= TH) {
                highIndex[i] = static_cast<int>(highVertices.size());
                highVertices.push_back(i);
            }
        }

        int highCount = static_cast<int>(highVertices.size());
        int wordCount = (n + 63) >> 6;

        vector<vector<unsigned long long>> highBits;
        if (highCount > 0) {
            highBits.assign(highCount, vector<unsigned long long>(wordCount, 0));

            for (int idx = 0; idx < highCount; ++idx) {
                int vertex = highVertices[idx];
                auto &row = highBits[idx];

                for (int neighbor : adj[vertex]) {
                    row[neighbor >> 6] |= 1ULL << (neighbor & 63);
                }
            }
        }

        vector<int> parent(n);
        vector<int> compSize(n);
        vector<vector<int>> members(n);

        for (int i = 0; i < n; ++i) {
            parent[i] = i;
            compSize[i] = 1;
            members[i].push_back(i);
        }

        auto findRoot = [&](int node) -> int {
            while (parent[node] != node) {
                parent[node] = parent[parent[node]];
                node = parent[node];
            }
            return node;
        };

        auto hasEdge = [&](int ca, int cb) -> bool {
            if (compSize[ca] > compSize[cb]) {
                swap(ca, cb);
            }

            int sb = compSize[cb];
            const vector<int> &smallPart = members[ca];
            const vector<int> &largePart = members[cb];

            for (int vertex : smallPart) {
                if (deg[vertex] >= TH && sb < deg[vertex]) {
                    int idx = highIndex[vertex];
                    const auto &row = highBits[idx];

                    for (int other : largePart) {
                        if ((row[other >> 6] >> (other & 63)) & 1ULL) {
                            return true;
                        }
                    }
                } else {
                    for (int neighbor : adj[vertex]) {
                        if (findRoot(neighbor) == cb) {
                            return true;
                        }
                    }
                }
            }

            return false;
        };

        int moleculeCount = n;
        vector<int> resetBuffer;
        resetBuffer.reserve(n);

        for (int queryIndex = 0; queryIndex < q; ++queryIndex) {
            int u, v;
            cin >> u >> v;
            --u;
            --v;

            int ru = findRoot(u);
            int rv = findRoot(v);

            if (ru == rv) {
                output += to_string(moleculeCount);
                output.push_back('\n');
                continue;
            }

            if (hasEdge(ru, rv)) {
                int sizeU = compSize[ru];
                int sizeV = compSize[rv];

                moleculeCount += sizeU + sizeV - 2;

                resetBuffer.clear();
                resetBuffer.swap(members[ru]);

                for (int atom : resetBuffer) {
                    parent[atom] = atom;
                    compSize[atom] = 1;
                    members[atom].clear();
                    members[atom].push_back(atom);
                }

                resetBuffer.clear();
                resetBuffer.swap(members[rv]);

                for (int atom : resetBuffer) {
                    parent[atom] = atom;
                    compSize[atom] = 1;
                    members[atom].clear();
                    members[atom].push_back(atom);
                }
            } else {
                if (compSize[ru] < compSize[rv]) {
                    swap(ru, rv);
                }

                parent[rv] = ru;
                compSize[ru] += compSize[rv];

                members[ru].insert(
                    members[ru].end(),
                    members[rv].begin(),
                    members[rv].end()
                );
                members[rv].clear();

                --moleculeCount;
            }

            output += to_string(moleculeCount);
            output.push_back('\n');
        }
    }

    cout << output;
    return 0;
}
