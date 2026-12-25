#include <iostream>
#include <vector>
#include <algorithm>
#include <utility>

static const int MAX_NODES = 200000 + 5;

struct Node {
    long long val;
    long long lazy;
    unsigned long long priority;
    int left;
    int right;
    int size;
    int id;
};

static Node treeNodes[MAX_NODES];
static int nodeCount = 0;
static unsigned long long rngState = 0x123456789abcdef0ULL;

static unsigned long long nextRandom() {
    rngState += 0x9e3779b97f4a7c15ULL;
    unsigned long long z = rngState;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static inline int getSize(int t) {
    return t == 0 ? 0 : treeNodes[t].size;
}

static inline void pull(int t) {
    treeNodes[t].size =
        1 + getSize(treeNodes[t].left) + getSize(treeNodes[t].right);
}

static inline void applyAdd(int t, long long delta) {
    if (t == 0) return;
    treeNodes[t].val += delta;
    treeNodes[t].lazy += delta;
}

static inline void push(int t) {
    if (t == 0 || treeNodes[t].lazy == 0) return;
    long long delta = treeNodes[t].lazy;
    applyAdd(treeNodes[t].left, delta);
    applyAdd(treeNodes[t].right, delta);
    treeNodes[t].lazy = 0;
}

static int createNode(long long value) {
    ++nodeCount;
    treeNodes[nodeCount].val = value;
    treeNodes[nodeCount].lazy = 0;
    treeNodes[nodeCount].priority = nextRandom();
    treeNodes[nodeCount].left = 0;
    treeNodes[nodeCount].right = 0;
    treeNodes[nodeCount].size = 1;
    treeNodes[nodeCount].id = nodeCount;
    return nodeCount;
}

static void splitBySize(int t, int k, int &a, int &b) {
    if (t == 0) {
        a = 0;
        b = 0;
        return;
    }
    if (k <= 0) {
        a = 0;
        b = t;
        return;
    }
    if (k >= treeNodes[t].size) {
        a = t;
        b = 0;
        return;
    }

    push(t);
    int leftSize = getSize(treeNodes[t].left);

    if (k <= leftSize) {
        int x, y;
        splitBySize(treeNodes[t].left, k, x, y);
        treeNodes[t].left = y;
        pull(t);
        a = x;
        b = t;
    } else {
        int x, y;
        splitBySize(treeNodes[t].right, k - leftSize - 1, x, y);
        treeNodes[t].right = x;
        pull(t);
        a = t;
        b = y;
    }
}

static void splitByKey(int t, long long keyValue, int keyId, int &a, int &b) {
    if (t == 0) {
        a = 0;
        b = 0;
        return;
    }

    push(t);
    bool isLess = treeNodes[t].val < keyValue ||
                  (treeNodes[t].val == keyValue && treeNodes[t].id < keyId);

    if (isLess) {
        int x, y;
        splitByKey(treeNodes[t].right, keyValue, keyId, x, y);
        treeNodes[t].right = x;
        pull(t);
        a = t;
        b = y;
    } else {
        int x, y;
        splitByKey(treeNodes[t].left, keyValue, keyId, x, y);
        treeNodes[t].left = y;
        pull(t);
        a = x;
        b = t;
    }
}

static int unite(int a, int b) {
    if (a == 0 || b == 0) return a == 0 ? b : a;

    if (treeNodes[a].priority < treeNodes[b].priority) {
        std::swap(a, b);
    }

    push(a);
    int x, y;
    splitByKey(b, treeNodes[a].val, treeNodes[a].id, x, y);
    treeNodes[a].left = unite(treeNodes[a].left, x);
    treeNodes[a].right = unite(treeNodes[a].right, y);
    pull(a);
    return a;
}

static int mergeSequence(int a, int b) {
    if (a == 0 || b == 0) return a == 0 ? b : a;

    if (treeNodes[a].priority > treeNodes[b].priority) {
        push(a);
        treeNodes[a].right = mergeSequence(treeNodes[a].right, b);
        pull(a);
        return a;
    } else {
        push(b);
        treeNodes[b].left = mergeSequence(a, treeNodes[b].left);
        pull(b);
        return b;
    }
}

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    int testCount;
    std::cin >> testCount;

    while (testCount--) {
        int n;
        std::cin >> n;

        std::vector<int> initialWeight(n + 1);
        for (int i = 1; i <= n; ++i) {
            std::cin >> initialWeight[i];
        }

        std::vector<std::vector<int>> adjacency(n + 1);
        for (int i = 0; i < n - 1; ++i) {
            int u, v;
            std::cin >> u >> v;
            adjacency[u].push_back(v);
            adjacency[v].push_back(u);
        }

        nodeCount = 0;

        std::vector<int> parent(n + 1, 0);
        std::vector<int> order;
        order.reserve(n);

        std::vector<int> dfsStack;
        dfsStack.reserve(n);
        dfsStack.push_back(1);
        parent[1] = -1;

        while (!dfsStack.empty()) {
            int v = dfsStack.back();
            dfsStack.pop_back();
            order.push_back(v);

            for (int u : adjacency[v]) {
                if (u != parent[v]) {
                    parent[u] = v;
                    dfsStack.push_back(u);
                }
            }
        }

        std::vector<int> lowerBound(n + 1, 0);
        std::vector<int> treapRoot(n + 1, 0);
        std::vector<long long> baseValue(n + 1, 0);

        for (int idx = n - 1; idx >= 0; --idx) {
            int v = order[idx];

            int currentLower = 0;
            int currentRoot = 0;
            long long currentBase = 0;

            for (int u : adjacency[v]) {
                if (parent[u] == v) {
                    currentLower += lowerBound[u];
                    currentBase += baseValue[u];
                    currentRoot = unite(currentRoot, treapRoot[u]);
                }
            }

            if (initialWeight[v] == 0) {
                currentLower -= 1;
                int inserted = createNode(0);
                currentRoot = unite(currentRoot, inserted);
            } else {
                currentLower += initialWeight[v];
            }

            int slopeCount = getSize(currentRoot);

            int prefixCount = 0;
            if (slopeCount > 0 && currentLower <= -2) {
                long long maxStep = (-2LL - static_cast<long long>(currentLower)) / 2;
                long long count = maxStep + 1;
                if (count > slopeCount) count = slopeCount;
                prefixCount = static_cast<int>(count);
            }

            int middleCount = 0;
            if (slopeCount > 0 && currentLower <= -1 &&
                (currentLower % 2 != 0)) {
                long long position =
                    (-1LL - static_cast<long long>(currentLower)) / 2;
                if (position >= 0 && position < static_cast<long long>(slopeCount)) {
                    middleCount = 1;
                }
            }

            int partA, partB, partC, partD;
            splitBySize(currentRoot, prefixCount, partA, partB);
            splitBySize(partB, middleCount, partC, partD);

            applyAdd(partA, -2);
            applyAdd(partD, 2);

            currentRoot = mergeSequence(partA, partC);
            currentRoot = mergeSequence(currentRoot, partD);

            currentBase += currentLower < 0
                               ? -static_cast<long long>(currentLower)
                               : static_cast<long long>(currentLower);

            lowerBound[v] = currentLower;
            treapRoot[v] = currentRoot;
            baseValue[v] = currentBase;
        }

        long long negativeSlopeSum = 0;
        std::vector<int> inorderStack;
        inorderStack.reserve(n);

        int current = treapRoot[1];
        while (current != 0 || !inorderStack.empty()) {
            while (current != 0) {
                push(current);
                inorderStack.push_back(current);
                current = treeNodes[current].left;
            }

            current = inorderStack.back();
            inorderStack.pop_back();

            if (treeNodes[current].val < 0) {
                negativeSlopeSum += treeNodes[current].val;
            }

            current = treeNodes[current].right;
        }

        std::cout << baseValue[1] + negativeSlopeSum << '\n';
    }

    return 0;
}
