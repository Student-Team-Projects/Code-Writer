#include <bits/stdc++.h>
using namespace std;

// Maximum total n over all tests is 5e5.
static const int MAXN = 500005;
static const int MAXNODE = 4 * MAXN + 20;
static const int NEG = -1000000007;

// Kadane summary of a sequence:
// sum  : total sum
// pref : maximum prefix sum
// suff : maximum suffix sum
// best : maximum subarray sum
struct Hist {
    int sum, pref, suff, best;
};

// A "Word" describes a time-ordered block of operations applied to a whole
// range. For each possible value the point can have *before* this block
// (encoded as state 0 = -1, 1 = 0, 2 = 1), it stores:
//   body[s] : summary of all values appended strictly between operations
//             of the block (excluding the leading run before the first op
//             and the trailing run after the last op),
//   fin[s]  : state of the value after the block.
struct Word {
    int first, last;      // times of first and last operation in the block
    Hist body[3];
    unsigned char fin[3];
};

static Word seg[MAXNODE];
static int a0[MAXN];

static inline Hist emptyHist() {
    Hist h;
    h.sum = 0;
    h.pref = NEG;
    h.suff = NEG;
    h.best = NEG;
    return h;
}

// Summary of value v repeated len times (len >= 0).
static inline Hist repeatVal(int v, int len) {
    if (len <= 0) return emptyHist();
    Hist h;
    h.sum = v * len;
    if (v >= 0) {
        h.pref = h.suff = h.best = h.sum;
    } else {
        h.pref = h.suff = h.best = -1;
    }
    return h;
}

static inline Hist combineHist(const Hist &A, const Hist &B) {
    if (A.best == NEG) return B;
    if (B.best == NEG) return A;
    Hist C;
    C.sum = A.sum + B.sum;
    C.pref = max(A.pref, A.sum + B.pref);
    C.suff = max(B.suff, B.sum + A.suff);
    int m = A.best;
    if (B.best > m) m = B.best;
    int cross = A.suff + B.pref;
    if (cross > m) m = cross;
    C.best = m;
    return C;
}

// Transform of one operation, given as a mapping on states 0,1,2.
static inline void getTransform(int type, int x, int g[3]) {
    if (type == 1) {
        int idx = x + 1;
        g[0] = g[1] = g[2] = idx;
    } else if (type == 2) {
        // v -> -v
        g[0] = 2; g[1] = 1; g[2] = 0;
    } else {
        // v -> max(v, 0)
        g[0] = 1; g[1] = 1; g[2] = 2;
    }
}

// Append one operation (time t, given transform) to the block of a node.
static inline void appendOp(int node, int t, int type, int x) {
    Word &w = seg[node];
    int g[3];
    getTransform(type, x, g);

    if (w.first == 0) {
        w.first = t;
        w.last = t;
        w.body[0] = w.body[1] = w.body[2] = emptyHist();
        w.fin[0] = (unsigned char)g[0];
        w.fin[1] = (unsigned char)g[1];
        w.fin[2] = (unsigned char)g[2];
        return;
    }

    int gap = t - w.last;   // fill the run of the old value
    for (int s = 0; s < 3; ++s) {
        int mid = (int)w.fin[s];
        Hist add = repeatVal(mid - 1, gap);
        w.body[s] = combineHist(w.body[s], add);
        w.fin[s] = (unsigned char)g[mid];
    }
    w.last = t;
}

// A <- "A then B"; requires both blocks non-empty.
static inline void composeInPlace(Word &A, const Word &B) {
    int gap = B.first - A.last;
    Word tmp;
    tmp.first = A.first;
    tmp.last = B.last;
    for (int s = 0; s < 3; ++s) {
        int mid = (int)A.fin[s];
        Hist add = repeatVal(mid - 1, gap);
        Hist body = combineHist(A.body[s], add);
        body = combineHist(body, B.body[mid]);
        tmp.body[s] = body;
        tmp.fin[s] = B.fin[mid];
    }
    A = tmp;
}

static inline void applyToChild(int child, const Word &P) {
    Word &C = seg[child];
    if (C.first == 0) {
        C = P;
        return;
    }
    composeInPlace(C, P);
}

static inline void pushNode(int node) {
    Word &P = seg[node];
    if (P.first == 0) return;
    applyToChild(node << 1, P);
    applyToChild(node << 1 | 1, P);
    P.first = 0;
    P.last = 0;
}

static void rangeUpdate(int node, int L, int R, int ql, int qr,
                        int t, int type, int x) {
    if (ql <= L && R <= qr) {
        appendOp(node, t, type, x);
        return;
    }
    if (L == R) return;

    pushNode(node);

    int mid = (L + R) >> 1;
    if (ql <= mid) {
        rangeUpdate(node << 1, L, mid, ql, qr, t, type, x);
    }
    if (qr > mid) {
        rangeUpdate(node << 1 | 1, mid + 1, R, ql, qr, t, type, x);
    }
}

// Collect the block on the root-to-p path, in chronological order.
static void getWordRec(int node, int L, int R, int p, Word &res) {
    if (L == R) {
        res = seg[node];
        return;
    }

    int mid = (L + R) >> 1;
    if (p <= mid) {
        getWordRec(node << 1, L, mid, p, res);
    } else {
        getWordRec(node << 1 | 1, mid + 1, R, p, res);
    }

    Word &P = seg[node];
    if (P.first != 0) {
        if (res.first == 0) {
            res = P;
        } else {
            composeInPlace(res, P);
        }
    }
}

// History considered: versions 0 .. target-1 (target is the operation index).
static int queryAnswer(int p, int target, int n) {
    Word w;
    w.first = 0;
    getWordRec(1, 1, n, p, w);

    int initialValue = a0[p];

    if (w.first == 0) {
        return repeatVal(initialValue, target).best;
    }

    int s0 = initialValue + 1;

    Hist M = repeatVal(initialValue, w.first);      // versions 0 .. first-1
    M = combineHist(M, w.body[s0]);                 // values between operations

    int finalValue = (int)w.fin[s0] - 1;
    int finalLen = target - w.last;                 // versions last .. target-1
    M = combineHist(M, repeatVal(finalValue, finalLen));

    return M.best;
}

static inline int decodePos(uint64_t y, uint64_t lastans, int n) {
    uint64_t z = (y ^ lastans) % (uint64_t)n;
    return (int)z + 1;
}

static void appendInt(string &out, int x) {
    if (x == 0) {
        out.push_back('0');
        out.push_back('\n');
        return;
    }
    if (x < 0) {
        out.push_back('-');
        x = -x;
    }
    char s[16];
    int n = 0;
    while (x > 0) {
        s[n++] = (char)('0' + x % 10);
        x /= 10;
    }
    while (n > 0) {
        out.push_back(s[--n]);
    }
    out.push_back('\n');
}

struct FastScanner {
    static const int BUFSIZE = 1 << 20;
    char buf[BUFSIZE];
    int idx = 0, sz = 0;

    inline char getChar() {
        if (idx >= sz) {
            sz = (int)fread(buf, 1, BUFSIZE, stdin);
            idx = 0;
            if (sz == 0) return 0;
        }
        return buf[idx++];
    }

    int nextInt() {
        char c = getChar();
        while (c != '-' && (c < '0' || c > '9')) {
            if (!c) return 0;
            c = getChar();
        }
        int sign = 1;
        if (c == '-') {
            sign = -1;
            c = getChar();
        }
        int val = 0;
        while (c >= '0' && c <= '9') {
            val = val * 10 + (c - '0');
            c = getChar();
        }
        return val * sign;
    }

    template <class T>
    T nextUnsigned() {
        char c = getChar();
        while (c < '0' || c > '9') {
            if (!c) return 0;
            c = getChar();
        }
        T val = 0;
        while (c >= '0' && c <= '9') {
            val = val * (T)10 + (T)(c - '0');
            c = getChar();
        }
        return val;
    }
};

int main() {
    FastScanner fs;

    int T = fs.nextInt();

    string output;
    output.reserve(1 << 23);

    while (T--) {
        int n = fs.nextInt();
        int q = fs.nextInt();

        for (int i = 1; i <= n; ++i) {
            a0[i] = fs.nextInt();
        }

        int lim = 4 * n + 4;
        for (int i = 0; i <= lim; ++i) {
            seg[i].first = 0;
        }

        uint64_t lastans = 0;

        for (int i = 1; i <= q; ++i) {
            int type = fs.nextInt();

            if (type == 1) {
                uint64_t u = fs.nextUnsigned<uint64_t>();
                uint64_t v = fs.nextUnsigned<uint64_t>();
                int x = fs.nextInt();

                int l = decodePos(u, lastans, n);
                int r = decodePos(v, lastans, n);
                if (l > r) swap(l, r);

                rangeUpdate(1, 1, n, l, r, i, type, x);
            } else if (type == 2 || type == 3) {
                uint64_t u = fs.nextUnsigned<uint64_t>();
                uint64_t v = fs.nextUnsigned<uint64_t>();

                int l = decodePos(u, lastans, n);
                int r = decodePos(v, lastans, n);
                if (l > r) swap(l, r);

                rangeUpdate(1, 1, n, l, r, i, type, 0);
            } else {
                uint64_t u = fs.nextUnsigned<uint64_t>();

                int p = decodePos(u, lastans, n);
                int ans = queryAnswer(p, i, n);

                appendInt(output, ans);
                lastans = (uint64_t)ans;
            }
        }
    }

    fwrite(output.c_str(), 1, output.size(), stdout);
    return 0;
}
