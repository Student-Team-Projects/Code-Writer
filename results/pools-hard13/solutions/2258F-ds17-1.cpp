#include <bits/stdc++.h>
using namespace std;

static const int MAXN = 200005;

struct Node {
    int l, r;
    int key;
    int sz;
    int lazy;
    unsigned prio;
    long long sum;
};

Node tr[MAXN];
int ptr;
uint32_t rngState;

uint32_t nextRand() {
    rngState ^= rngState << 13;
    rngState ^= rngState >> 17;
    rngState ^= rngState << 5;
    return rngState;
}

int sz(int t) {
    return t ? tr[t].sz : 0;
}

long long sumTree(int t) {
    return t ? tr[t].sum : 0LL;
}

void applyAdd(int t, int add) {
    if (!t) return;
    tr[t].key += add;
    tr[t].lazy += add;
    tr[t].sum += 1LL * add * tr[t].sz;
}

void push(int t) {
    if (t && tr[t].lazy != 0) {
        int z = tr[t].lazy;
        applyAdd(tr[t].l, z);
        applyAdd(tr[t].r, z);
        tr[t].lazy = 0;
    }
}

void pull(int t) {
    tr[t].sz = 1 + sz(tr[t].l) + sz(tr[t].r);
    tr[t].sum = (long long)tr[t].key + sumTree(tr[t].l) + sumTree(tr[t].r);
}

int newNode(int key) {
    ++ptr;
    tr[ptr].l = tr[ptr].r = 0;
    tr[ptr].key = key;
    tr[ptr].sz = 1;
    tr[ptr].lazy = 0;
    tr[ptr].sum = key;
    tr[ptr].prio = nextRand();
    return ptr;
}

int mergeTreap(int a, int b) {
    if (!a || !b) return a ? a : b;

    if (tr[a].prio > tr[b].prio) {
        push(a);
        tr[a].r = mergeTreap(tr[a].r, b);
        pull(a);
        return a;
    } else {
        push(b);
        tr[b].l = mergeTreap(a, tr[b].l);
        pull(b);
        return b;
    }
}

void splitBySize(int t, int k, int &a, int &b) {
    if (!t) {
        a = b = 0;
        return;
    }

    push(t);
    int leftSize = sz(tr[t].l);

    if (k <= leftSize) {
        int x, y;
        splitBySize(tr[t].l, k, x, y);
        tr[t].l = y;
        a = x;
        b = t;
        pull(b);
    } else {
        int x, y;
        splitBySize(tr[t].r, k - leftSize - 1, x, y);
        tr[t].r = x;
        a = t;
        b = y;
        pull(a);
    }
}

void splitByKey(int t, int key, int &a, int &b) {
    if (!t) {
        a = b = 0;
        return;
    }

    push(t);

    if (tr[t].key < key) {
        int x, y;
        splitByKey(tr[t].r, key, x, y);
        tr[t].r = x;
        a = t;
        b = y;
        pull(a);
    } else {
        int x, y;
        splitByKey(tr[t].l, key, x, y);
        tr[t].l = y;
        a = x;
        b = t;
        pull(b);
    }
}

int unite(int a, int b) {
    if (!a || !b) return a ? a : b;

    if (tr[a].prio < tr[b].prio) {
        swap(a, b);
    }

    push(a);

    int bl, br;
    splitByKey(b, tr[a].key, bl, br);

    tr[a].l = unite(tr[a].l, bl);
    tr[a].r = unite(tr[a].r, br);
    pull(a);

    return a;
}

int insertKey(int t, int key) {
    int a, b;
    splitByKey(t, key, a, b);

    int nd = newNode(key);
    return mergeTreap(mergeTreap(a, nd), b);
}

long long sumNegative(int t) {
    if (!t) return 0;

    push(t);

    if (tr[t].key < 0) {
        return sumTree(tr[t].l) + tr[t].key + sumNegative(tr[t].r);
    } else {
        return sumNegative(tr[t].l);
    }
}

int a[MAXN];
int headArr[MAXN], toArr[2 * MAXN], nextArr[2 * MAXN];
int edgeCnt;

int parentArr[MAXN];
int Lv[MAXN], Rv[MAXN], rootNode[MAXN];
long long baseArr[MAXN];

void addEdge(int u, int v) {
    toArr[edgeCnt] = v;
    nextArr[edgeCnt] = headArr[u];
    headArr[u] = edgeCnt++;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int T;
    cin >> T;

    while (T--) {
        int n;
        cin >> n;

        for (int i = 1; i <= n; ++i) {
            cin >> a[i];
            headArr[i] = -1;
        }

        edgeCnt = 0;

        for (int i = 1; i < n; ++i) {
            int u, v;
            cin >> u >> v;
            addEdge(u, v);
            addEdge(v, u);
        }

        ptr = 0;
        rngState = 2463534242u ^ (uint32_t)n ^ (uint32_t)T;

        vector<int> order;
        order.reserve(n);

        vector<int> st;
        st.reserve(n);

        parentArr[1] = 0;
        st.push_back(1);

        while (!st.empty()) {
            int v = st.back();
            st.pop_back();

            order.push_back(v);

            for (int e = headArr[v]; e != -1; e = nextArr[e]) {
                int u = toArr[e];
                if (u == parentArr[v]) continue;

                parentArr[u] = v;
                st.push_back(u);
            }
        }

        for (int oi = (int)order.size() - 1; oi >= 0; --oi) {
            int v = order[oi];

            int Lc = 0, Rc = 0;
            int rootC = 0;
            long long baseC = 0;

            for (int e = headArr[v]; e != -1; e = nextArr[e]) {
                int u = toArr[e];
                if (parentArr[u] == v) {
                    Lc += Lv[u];
                    Rc += Rv[u];
                    baseC += baseArr[u];
                    rootC = unite(rootC, rootNode[u]);
                }
            }

            if (a[v] == 0) {
                --Lc;
                ++Rc;
                rootC = insertKey(rootC, 0);
            } else if (a[v] == 1) {
                ++Lc;
                ++Rc;
            } else {
                --Lc;
                --Rc;
            }

            baseC += (Lc < 0 ? -(long long)Lc : (long long)Lc);

            int m = sz(rootC);

            if (m > 0) {
                int neg = 0;
                int mid = 0;

                if (Lc <= -2) {
                    int imax = (-2 - Lc) / 2;
                    long long cnt = (long long)imax + 1;
                    if (cnt > m) neg = m;
                    else neg = (int)cnt;
                }

                if (Lc <= -1) {
                    int diff = -1 - Lc;
                    if (diff % 2 == 0) {
                        int idx = diff / 2;
                        if (idx < m) mid = 1;
                    }
                }

                int pos = m - neg - mid;

                if (neg > 0) {
                    int A, B;
                    splitBySize(rootC, neg, A, B);
                    applyAdd(A, -2);
                    rootC = mergeTreap(A, B);
                }

                if (pos > 0) {
                    int A, B;
                    splitBySize(rootC, m - pos, A, B);
                    applyAdd(B, 2);
                    rootC = mergeTreap(A, B);
                }
            }

            Lv[v] = Lc;
            Rv[v] = Rc;
            baseArr[v] = baseC;
            rootNode[v] = rootC;
        }

        long long answer = baseArr[1] + sumNegative(rootNode[1]);
        cout << answer << '\n';
    }

    return 0;
}
