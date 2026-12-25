#include <bits/stdc++.h>
using namespace std;
typedef long long ll;

static const int MAXN = 200005;

// ---------- treap over a sorted multiset of slope values ----------
// in-order traversal = non-decreasing effective values; 0 = null node.
// lazy[x] = pending add for the whole subtree of x (including x itself).
static int lc_[MAXN + 10], rc_[MAXN + 10], sz_[MAXN + 10];
static ll val_[MAXN + 10], sm_[MAXN + 10], lz_[MAXN + 10];
static unsigned pr_[MAXN + 10];
static int freeStk_[MAXN + 10];
static int freeCnt_ = 0, poolCnt_ = 0;

static unsigned long long rngState_ = 0x243F6A8885A308D3ULL;
static inline unsigned rnd32_() {
    rngState_ += 0x9E3779B97F4A7C15ULL;
    unsigned long long z = rngState_;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return (unsigned)((z ^ (z >> 31)) >> 32);
}

static inline int newNode_(ll v) {
    int x = freeCnt_ ? freeStk_[--freeCnt_] : ++poolCnt_;
    lc_[x] = 0; rc_[x] = 0; sz_[x] = 1;
    val_[x] = v; sm_[x] = v; lz_[x] = 0;
    pr_[x] = rnd32_();
    return x;
}

static inline void applyAdd_(int x, ll d) {
    if (x) { lz_[x] += d; sm_[x] += d * (ll)sz_[x]; }
}

static inline void push_(int x) {
    ll d = lz_[x];
    if (d) {
        lz_[x] = 0;
        val_[x] += d;               // bake own share
        applyAdd_(lc_[x], d);
        applyAdd_(rc_[x], d);
    }
}

// sum[x] = sum of effective values in subtree, using
// sum(x) = val(x) + lazy(x)*sz(x) + sum(l) + sum(r)
static inline void pull_(int x) {
    int l = lc_[x], r = rc_[x];
    sz_[x] = 1 + sz_[l] + sz_[r];
    sm_[x] = val_[x] + lz_[x] * (ll)sz_[x] + sm_[l] + sm_[r];
}

// split by effective value: a = elements <= v, b = elements > v
static void splitLE_(int t, ll v, int &a, int &b) {
    if (!t) { a = 0; b = 0; return; }
    push_(t);
    if (val_[t] <= v) {
        splitLE_(rc_[t], v, rc_[t], b);
        a = t;
    } else {
        splitLE_(lc_[t], v, a, lc_[t]);
        b = t;
    }
    pull_(t);
}

// split by rank: a = first k elements, b = rest
static void splitRank_(int t, int k, int &a, int &b) {
    if (!t) { a = 0; b = 0; return; }
    push_(t);
    int ls = sz_[lc_[t]];
    if (ls >= k) {
        splitRank_(lc_[t], k, a, lc_[t]);
        b = t;
    } else {
        splitRank_(rc_[t], k - ls - 1, rc_[t], b);
        a = t;
    }
    pull_(t);
}

// merge two treaps whose key ranges are ordered (all a <= all b);
// pushdowns along the path keep newly attached nodes exact.
static int mergePrio_(int a, int b) {
    if (!a) return b;
    if (!b) return a;
    if (pr_[a] > pr_[b]) {
        push_(a);
        rc_[a] = mergePrio_(rc_[a], b);
        pull_(a);
        return a;
    }
    push_(b);
    lc_[b] = mergePrio_(a, lc_[b]);
    pull_(b);
    return b;
}

static int insertVal_(int t, ll v) {
    int a = 0, b = 0;
    splitLE_(t, v, a, b);
    return mergePrio_(mergePrio_(a, newNode_(v)), b);
}

// collect all effective values (destroys the treap, recycles nodes)
static void extract_(int t, vector<ll> &out) {
    if (!t) return;
    push_(t);
    out.push_back(val_[t]);
    extract_(lc_[t], out);
    extract_(rc_[t], out);
    freeStk_[freeCnt_++] = t;
}

// ---------- graph / DP ----------
static int head_[MAXN], nxt_[2 * MAXN], dst_[2 * MAXN], ecnt_ = 0;
static int par_[MAXN], order_[MAXN], zcnt_[MAXN], aArr_[MAXN], rt_[MAXN];
static ll fsum_[MAXN], base_[MAXN];
static int stk_[MAXN + 10];
static int chBuf_[MAXN];
static vector<ll> extBuf_;

static inline int readInt_(const char *&p) {
    while (*p && (*p < '0' || *p > '9') && *p != '-') ++p;
    int s = 1;
    if (*p == '-') { s = -1; ++p; }
    long x = 0;
    while (*p >= '0' && *p <= '9') x = x * 10 + (*p++ - '0');
    return (int)(s * x);
}

int main() {
    char *ibuf = new char[(1u << 25) + 1];
    size_t len = fread(ibuf, 1, 1u << 25, stdin);
    ibuf[len] = '\0';
    const char *p = ibuf;

    extBuf_.reserve(MAXN + 10);

    int T = readInt_(p);
    string out;
    while (T-- > 0) {
        int n = readInt_(p);
        for (int i = 1; i <= n; ++i) aArr_[i] = readInt_(p);
        ecnt_ = 0;
        for (int i = 1; i <= n; ++i) head_[i] = 0;
        for (int i = 0; i < n - 1; ++i) {
            int u = readInt_(p), v = readInt_(p);
            dst_[++ecnt_] = v; nxt_[ecnt_] = head_[u]; head_[u] = ecnt_;
            dst_[++ecnt_] = u; nxt_[ecnt_] = head_[v]; head_[v] = ecnt_;
        }
        // iterative DFS preorder
        {
            int top = 0, cnt = 0;
            stk_[top++] = 1; par_[1] = 0;
            while (top) {
                int u = stk_[--top];
                order_[cnt++] = u;
                for (int e = head_[u]; e; e = nxt_[e]) {
                    int w = dst_[e];
                    if (w != par_[u]) { par_[w] = u; stk_[top++] = w; }
                }
            }
        }
        freeCnt_ = 0; poolCnt_ = 0;
        // reversed preorder = children processed before parent
        for (int idx = n - 1; idx >= 0; --idx) {
            int u = order_[idx];
            int chCnt = 0;
            for (int e = head_[u]; e; e = nxt_[e]) {
                int c = dst_[e];
                if (c != par_[u]) chBuf_[chCnt++] = c;
            }
            ll baseTot = 0, fs = (aArr_[u] != 0) ? (ll)aArr_[u] : 0;
            int zc = (aArr_[u] == 0) ? 1 : 0;
            int mx = 0;
            for (int i = 0; i < chCnt; ++i) {
                int c = chBuf_[i];
                baseTot += base_[c];
                fs += fsum_[c];
                zc += zcnt_[c];
                if (sz_[rt_[c]] > sz_[mx]) mx = rt_[c];
            }
            // small-to-large: absorb all other children into the largest
            extBuf_.clear();
            for (int i = 0; i < chCnt; ++i) {
                int c = chBuf_[i];
                if (rt_[c] != mx) extract_(rt_[c], extBuf_);
            }
            for (size_t i = 0; i < extBuf_.size(); ++i) mx = insertVal_(mx, extBuf_[i]);

            ll W = (ll)zc - fs;
            if (aArr_[u] == 0) {
                // psi(i) = min(Psi(i-1), Psi(i)) == insert slope 0 at rank r
                int La = 0, Rb = 0;
                splitLE_(mx, 0, La, Rb);
                mx = mergePrio_(mergePrio_(La, newNode_(0)), Rb);
            }
            // add |s_v| = |2i - W|: -2 on prefix ranks, +2 on suffix ranks
            ll Ph = (W >= 0) ? (W >> 1) : 0;        // floor(W/2), clamped
            ll Ih = (W >= 0) ? ((W + 1) >> 1) : 0;  // ceil(W/2), clamped
            if (Ph > 0) {
                int A = 0, B = 0;
                splitRank_(mx, (int)Ph, A, B);
                applyAdd_(A, -2);
                mx = mergePrio_(A, B);
            }
            if (Ih < (ll)sz_[mx]) {
                int A = 0, B = 0;
                splitRank_(mx, (int)Ih, A, B);
                applyAdd_(B, 2);
                mx = mergePrio_(A, B);
            }
            zcnt_[u] = zc;
            fsum_[u] = fs;
            base_[u] = baseTot + (W < 0 ? -W : W);
            rt_[u] = mx;
        }
        {
            int La = 0, Rb = 0;
            splitLE_(rt_[1], 0, La, Rb);
            ll ans = base_[1] + (La ? sm_[La] : 0);
            out += to_string(ans);
            out += '\n';
        }
    }
    fwrite(out.data(), 1, out.size(), stdout);
    return 0;
}
