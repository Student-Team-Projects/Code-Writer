#include <iostream>
#include <vector>
#include <cstdint>
#include <algorithm>
#include <utility>

using namespace std;

static inline long long absll(long long value) {
    return value < 0 ? -value : value;
}

class SlopeTreap {
public:
    struct Node {
        int l, r;
        uint32_t priority;
        int sz;
        int val;
        int id;
        int lazy;
    };

    vector<Node> nodes;
    uint32_t rngState;
    int nextId;

    SlopeTreap() : rngState(2463534242u), nextId(0) {
        nodes.reserve(200005);
    }

    void reset() {
        nodes.clear();
        nodes.push_back(Node{0, 0, 0u, 0, 0, 0, 0});
        nextId = 0;
    }

    uint32_t nextRandom() {
        rngState ^= rngState << 13;
        rngState ^= rngState >> 17;
        rngState ^= rngState << 5;
        return rngState;
    }

    int makeNode(int value) {
        int id = nextId++;
        nodes.push_back(Node{0, 0, nextRandom(), 1, value, id, 0});
        return static_cast<int>(nodes.size()) - 1;
    }

    int getSize(int root) const {
        return root == 0 ? 0 : nodes[root].sz;
    }

    void addAll(int root, int delta) {
        if (root == 0) return;
        nodes[root].val += delta;
        nodes[root].lazy += delta;
    }

    void push(int root) {
        if (root == 0) return;
        int delta = nodes[root].lazy;
        if (delta != 0) {
            addAll(nodes[root].l, delta);
            addAll(nodes[root].r, delta);
            nodes[root].lazy = 0;
        }
    }

    void pull(int root) {
        nodes[root].sz = 1 + getSize(nodes[root].l) + getSize(nodes[root].r);
    }

    void splitByKey(int root, int keyValue, int keyId, int &left, int &right) {
        if (root == 0) {
            left = 0;
            right = 0;
            return;
        }

        push(root);

        bool isLess = nodes[root].val < keyValue ||
                      (nodes[root].val == keyValue && nodes[root].id < keyId);

        if (isLess) {
            int middle = 0;
            splitByKey(nodes[root].r, keyValue, keyId, middle, right);
            nodes[root].r = middle;
            pull(root);
            left = root;
        } else {
            int middle = 0;
            splitByKey(nodes[root].l, keyValue, keyId, left, middle);
            nodes[root].l = middle;
            pull(root);
            right = root;
        }
    }

    int unite(int a, int b) {
        if (a == 0) return b;
        if (b == 0) return a;

        if (nodes[a].priority < nodes[b].priority) {
            swap(a, b);
        }

        push(a);

        int leftPart = 0;
        int rightPart = 0;
        splitByKey(b, nodes[a].val, nodes[a].id, leftPart, rightPart);

        nodes[a].l = unite(nodes[a].l, leftPart);
        nodes[a].r = unite(nodes[a].r, rightPart);
        pull(a);
        return a;
    }

    void splitByRank(int root, int count, int &left, int &right) {
        if (root == 0) {
            left = 0;
            right = 0;
            return;
        }

        push(root);

        int leftSize = getSize(nodes[root].l);

        if (count <= leftSize) {
            int middle = 0;
            splitByRank(nodes[root].l, count, left, middle);
            nodes[root].l = middle;
            pull(root);
            right = root;
        } else {
            int middle = 0;
            splitByRank(nodes[root].r, count - leftSize - 1, middle, right);
            nodes[root].r = middle;
            pull(root);
            left = root;
        }
    }

    int mergeOrdered(int a, int b) {
        if (a == 0) return b;
        if (b == 0) return a;

        if (nodes[a].priority > nodes[b].priority) {
            push(a);
            nodes[a].r = mergeOrdered(nodes[a].r, b);
            pull(a);
            return a;
        } else {
            push(b);
            nodes[b].l = mergeOrdered(a, nodes[b].l);
            pull(b);
            return b;
        }
    }

    int clampCount(long long value, int width) const {
        if (value <= 0) return 0;
        if (value >= width) return width;
        return static_cast<int>(value);
    }

    void addCost(int &root, int parity, long long leftCoordinate) {
        int width = getSize(root);
        if (width == 0) return;

        if (parity == 0) {
            int prefixCount = clampCount(-leftCoordinate, width);

            int leftPart = 0;
            int rightPart = 0;
            splitByRank(root, prefixCount, leftPart, rightPart);

            addAll(leftPart, -2);
            addAll(rightPart, 2);

            root = mergeOrdered(leftPart, rightPart);
        } else {
            long long firstRaw = -1LL - leftCoordinate;
            long long secondRaw = -leftCoordinate;

            int firstCount = clampCount(firstRaw, width);
            int secondCount = clampCount(secondRaw, width);

            int firstPart = 0;
            int middlePart = 0;
            int lastPart = 0;
            int rest = 0;

            splitByRank(root, firstCount, firstPart, rest);
            splitByRank(rest, secondCount - firstCount, middlePart, lastPart);

            addAll(firstPart, -2);
            addAll(lastPart, 2);

            root = mergeOrdered(mergeOrdered(firstPart, middlePart), lastPart);
        }
    }

    long long sumNegative(int root) {
        if (root == 0) return 0;

        long long result = 0;
        vector<int> work;
        work.reserve(getSize(root));
        work.push_back(root);

        while (!work.empty()) {
            int current = work.back();
            work.pop_back();

            push(current);

            if (nodes[current].val < 0) {
                result += nodes[current].val;
            }

            if (nodes[current].l != 0) {
                work.push_back(nodes[current].l);
            }
            if (nodes[current].r != 0) {
                work.push_back(nodes[current].r);
            }
        }

        return result;
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int testCount;
    cin >> testCount;

    SlopeTreap treap;

    while (testCount--) {
        int n;
        cin >> n;

        vector<int> initial(n + 1);
        for (int i = 1; i <= n; ++i) {
            cin >> initial[i];
        }

        vector<vector<int>> graph(n + 1);
        for (int i = 0; i < n - 1; ++i) {
            int u, v;
            cin >> u >> v;
            graph[u].push_back(v);
            graph[v].push_back(u);
        }

        vector<int> parent(n + 1, 0);
        vector<int> order;
        order.reserve(n);
        order.push_back(1);

        for (size_t i = 0; i < order.size(); ++i) {
            int v = order[i];
            for (int to : graph[v]) {
                if (to == parent[v]) continue;
                parent[to] = v;
                order.push_back(to);
            }
        }

        treap.reset();

        vector<int> parity(n + 1, 0);
        vector<int> roots(n + 1, 0);
        vector<long long> leftCoordinate(n + 1, 0);
        vector<long long> baseCost(n + 1, 0);

        for (int index = n - 1; index >= 0; --index) {
            int v = order[index];

            long long currentLeft = 0;
            long long currentBase = 0;
            int currentRoot = 0;
            int oddChildren = 0;

            for (int child : graph[v]) {
                if (child == parent[v]) continue;

                currentLeft += leftCoordinate[child];
                currentBase += baseCost[child];
                currentRoot = treap.unite(currentRoot, roots[child]);
                oddChildren += parity[child];
            }

            int vertexParity = (oddChildren + 1) & 1;
            int offset = (oddChildren + 1) / 2;

            if (initial[v] == 0) {
                currentLeft += static_cast<long long>(offset - 1);
                int newNode = treap.makeNode(0);
                currentRoot = treap.unite(currentRoot, newNode);
            } else {
                int signChoice = (initial[v] == 1 ? 0 : -1);
                currentLeft += static_cast<long long>(offset + signChoice);
            }

            currentBase += absll(2LL * currentLeft + vertexParity);
            treap.addCost(currentRoot, vertexParity, currentLeft);

            leftCoordinate[v] = currentLeft;
            baseCost[v] = currentBase;
            parity[v] = vertexParity;
            roots[v] = currentRoot;
        }

        long long answer = baseCost[1] + treap.sumNegative(roots[1]);
        cout << answer << '\n';
    }

    return 0;
}
