#include <cstdio>
#include <vector>
#include <algorithm>

struct FastInput {
    static const int BUFSIZE = 1 << 20;
    char buffer[BUFSIZE];
    int idx = 0, size = 0;

    inline char getChar() {
        if (idx >= size) {
            size = (int)fread(buffer, 1, BUFSIZE, stdin);
            idx = 0;
            if (size == 0) return 0;
        }
        return buffer[idx++];
    }

    template <typename T>
    bool readUInt(T& out) {
        char c;
        do {
            c = getChar();
            if (!c) return false;
        } while (c < '0' || c > '9');

        T val = 0;
        do {
            val = val * 10 + (c - '0');
            c = getChar();
        } while (c >= '0' && c <= '9');

        out = val;
        return true;
    }
};

struct FastOutput {
    static const int BUFSIZE = 1 << 20;
    char buffer[BUFSIZE];
    int idx = 0;

    ~FastOutput() {
        flush();
    }

    inline void flush() {
        if (idx > 0) {
            fwrite(buffer, 1, idx, stdout);
            idx = 0;
        }
    }

    inline void pushChar(char c) {
        if (idx >= BUFSIZE) flush();
        buffer[idx++] = c;
    }

    inline void writeInt(int x) {
        if (x == 0) {
            pushChar('0');
            return;
        }

        char s[12];
        int len = 0;
        while (x > 0) {
            s[len++] = char('0' + x % 10);
            x /= 10;
        }
        while (len > 0) {
            pushChar(s[--len]);
        }
    }
};

int main() {
    FastInput in;

    int n = 0, m = 0, q = 0;
    if (!in.readUInt(n)) return 0;
    in.readUInt(m);
    in.readUInt(q);

    int k[20] = {};
    for (int i = 0; i < n; ++i) {
        in.readUInt(k[i]);
    }

    int inMask[20] = {};
    for (int i = 0; i < m; ++i) {
        int u = 0, v = 0;
        in.readUInt(u);
        in.readUInt(v);
        --u;
        --v;
        inMask[v] |= (1 << u);
    }

    int need[20] = {};
    for (int v = 0; v < n; ++v) {
        int d = __builtin_popcount((unsigned)inMask[v]);
        need[v] = d - k[v] + 1;
    }

    int N = 1 << n;
    std::vector<int> trans(N);

    // Boolean transition for every threshold:
    // bit v is 1 iff the value at v is >= threshold.
    for (int mask = 0; mask < N; ++mask) {
        int res = 0;
        for (int v = 0; v < n; ++v) {
            int cnt = __builtin_popcount((unsigned)(mask & inMask[v]));
            if (cnt >= need[v]) {
                res |= (1 << v);
            }
        }
        trans[mask] = res;
    }

    // Decompose the functional graph of transition trans.
    std::vector<int> indeg(N, 0);
    for (int s = 0; s < N; ++s) {
        ++indeg[trans[s]];
    }

    std::vector<int> que(N);
    int head = 0, tail = 0;

    for (int s = 0; s < N; ++s) {
        if (indeg[s] == 0) {
            que[tail++] = s;
        }
    }

    std::vector<int> order;
    order.reserve(N);

    while (head < tail) {
        int u = que[head++];
        order.push_back(u);

        int v = trans[u];
        --indeg[v];
        if (indeg[v] == 0) {
            que[tail++] = v;
        }
    }

    std::vector<int> cycleId(N, -1);
    std::vector<int> posInCycle(N, -1);
    std::vector<int> entry(N, 0);
    std::vector<int> depth(N, 0);

    std::vector<int> cycleStart;
    std::vector<int> cycleLen;
    std::vector<int> cycleNodes;

    cycleStart.reserve(N);
    cycleLen.reserve(N);
    cycleNodes.reserve(N);

    for (int s = 0; s < N; ++s) {
        if (indeg[s] > 0 && cycleId[s] == -1) {
            int cid = (int)cycleLen.size();
            int start = (int)cycleNodes.size();

            int cur = s;
            int len = 0;

            do {
                cycleId[cur] = cid;
                posInCycle[cur] = len;
                entry[cur] = cur;
                cycleNodes.push_back(cur);

                cur = trans[cur];
                ++len;
            } while (cur != s);

            cycleStart.push_back(start);
            cycleLen.push_back(len);
        }
    }

    // For non-cycle states compute distance to the cycle and the first cycle state.
    for (int i = (int)order.size() - 1; i >= 0; --i) {
        int u = order[i];
        int p = trans[u];

        depth[u] = depth[p] + 1;
        entry[u] = entry[p];
    }

    // Binary lifting for small powers when t < depth[s].
    int LOG = 1;
    while ((1 << LOG) <= N) {
        ++LOG;
    }

    std::vector<std::vector<int>> jump(LOG, std::vector<int>(N));
    jump[0] = trans;

    for (int b = 1; b < LOG; ++b) {
        const std::vector<int>& prev = jump[b - 1];
        std::vector<int>& cur = jump[b];

        for (int s = 0; s < N; ++s) {
            cur[s] = prev[prev[s]];
        }
    }

    FastOutput out;
    int ans[20] = {};

    for (int qi = 0; qi < q; ++qi) {
        unsigned long long t = 0;
        in.readUInt(t);

        int a[20] = {};
        for (int i = 0; i < n; ++i) {
            in.readUInt(a[i]);
        }

        if (t == 0) {
            for (int i = 0; i < n; ++i) {
                if (i) out.pushChar(' ');
                out.writeInt(a[i]);
            }
            out.pushChar('\n');
            continue;
        }

        int vals[20] = {};
        for (int i = 0; i < n; ++i) {
            vals[i] = a[i];
        }

        std::sort(vals, vals + n);
        int ucnt = (int)(std::unique(vals, vals + n) - vals);

        for (int i = 0; i < n; ++i) {
            ans[i] = 0;
        }

        for (int vi = 0; vi < ucnt; ++vi) {
            int val = vals[vi];

            int mask = 0;
            for (int i = 0; i < n; ++i) {
                if (a[i] >= val) {
                    mask |= (1 << i);
                }
            }

            int s = mask;
            int res;

            if (t >= (unsigned long long)depth[s]) {
                int e = entry[s];
                int cid = cycleId[e];
                int len = cycleLen[cid];

                unsigned long long delta = t - (unsigned long long)depth[s];
                int rem = (int)(delta % (unsigned long long)len);

                int idx = cycleStart[cid] + (posInCycle[e] + rem) % len;
                res = cycleNodes[idx];
            } else {
                unsigned long long steps = t;
                int cur = s;
                int b = 0;

                while (steps != 0) {
                    if (steps & 1ULL) {
                        cur = jump[b][cur];
                    }
                    steps >>= 1;
                    ++b;
                }

                res = cur;
            }

            for (int v = 0; v < n; ++v) {
                if (res & (1 << v)) {
                    ans[v] = val;
                }
            }
        }

        for (int i = 0; i < n; ++i) {
            if (i) out.pushChar(' ');
            out.writeInt(ans[i]);
        }
        out.pushChar('\n');
    }

    out.flush();
    return 0;
}
