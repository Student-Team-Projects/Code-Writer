#include <bits/stdc++.h>
using namespace std;

static const int MOD = 1000000007;
static const int MAXN = 500005;

int pow2arr[MAXN];
int qval[MAXN];

int Lg[MAXN], Lh[MAXN], Lprod[MAXN], Lpref[MAXN];
int Rg[MAXN], Rh[MAXN], Rprod[MAXN], Rpref[MAXN];
int Lsz, Rsz;

static inline void pushFront(int g, int h) {
    ++Lsz;
    Lg[Lsz] = g;
    Lh[Lsz] = h;

    int w = h ? 1 : qval[g];
    int oldProd = (Lsz > 1) ? Lprod[Lsz - 1] : 1;
    int oldPre = (Lsz > 1) ? Lpref[Lsz - 1] : 0;

    Lprod[Lsz] = (int)(1LL * w * oldProd % MOD);

    int onePlus = oldPre + 1;
    if (onePlus == MOD) onePlus = 0;
    Lpref[Lsz] = (int)(1LL * w * onePlus % MOD);
}

static inline void pushBackR(int g, int h) {
    ++Rsz;
    Rg[Rsz] = g;
    Rh[Rsz] = h;

    int w = h ? 1 : qval[g];
    int oldProd = (Rsz > 1) ? Rprod[Rsz - 1] : 1;
    int oldPre = (Rsz > 1) ? Rpref[Rsz - 1] : 0;

    Rprod[Rsz] = (int)(1LL * oldProd * w % MOD);
    Rpref[Rsz] = (int)((oldPre + 1LL * oldProd * w) % MOD);
}

static inline void popFront(int &g, int &h) {
    if (Lsz == 0) {
        while (Rsz > 0) {
            int gg = Rg[Rsz];
            int hh = Rh[Rsz];
            --Rsz;
            pushFront(gg, hh);
        }
    }

    g = Lg[Lsz];
    h = Lh[Lsz];
    --Lsz;
}

static inline void popBack(int &g, int &h) {
    if (Rsz == 0) {
        while (Lsz > 0) {
            int gg = Lg[Lsz];
            int hh = Lh[Lsz];
            --Lsz;
            pushBackR(gg, hh);
        }
    }

    g = Rg[Rsz];
    h = Rh[Rsz];
    --Rsz;
}

static inline int totalPre() {
    int prodL = Lsz ? Lprod[Lsz] : 1;
    int preL = Lsz ? Lpref[Lsz] : 0;
    int preR = Rsz ? Rpref[Rsz] : 0;

    int res = preL + (int)(1LL * prodL * preR % MOD);
    if (res >= MOD) res -= MOD;
    return res;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    pow2arr[0] = 1;
    for (int i = 1; i < MAXN; ++i) {
        pow2arr[i] = (int)(2LL * pow2arr[i - 1] % MOD);
    }

    const int inv2 = (MOD + 1) / 2;
    int invPow = 1;
    qval[0] = 0;
    for (int i = 1; i < MAXN; ++i) {
        invPow = (int)(1LL * invPow * inv2 % MOD);
        qval[i] = 1 - invPow;
        if (qval[i] < 0) qval[i] += MOD;
    }

    int t;
    cin >> t;

    while (t--) {
        int n;
        cin >> n;

        string s;
        cin >> s;

        Lsz = 0;
        Rsz = 0;

        int cntS = 0;
        for (int i = 0; i < n; ++i) {
            int h = (s[i] == '1');
            cntS += h;
            pushBackR(1, h);
        }

        long long scaled = 0;

        while (Lsz + Rsz > 1) {
            int len = Lsz + Rsz;

            if (len >= 3) {
                int g0, h0, gl, hl, gp, hp;

                popFront(g0, h0);
                popBack(gl, hl);
                popBack(gp, hp);

                int mg = g0 + gl;
                int mh = h0 | hl;

                pushFront(mg, mh);
                pushFront(gp, hp);

                scaled += totalPre();
                if (scaled >= MOD) scaled -= MOD;
            } else {
                int g0, h0, gl, hl;

                popFront(g0, h0);
                popBack(gl, hl);

                int mg = g0 + gl;
                int mh = h0 | hl;

                pushFront(mg, mh);

                scaled += totalPre();
                if (scaled >= MOD) scaled -= MOD;

                break;
            }
        }

        int ans = (int)(scaled * pow2arr[n - cntS] % MOD);
        cout << ans << '\n';
    }

    return 0;
}
