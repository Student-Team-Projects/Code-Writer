#include <cstdio>
#include <vector>
#include <algorithm>
using namespace std;
typedef long long ll;

static const ll INF = (ll)1e18;

static int n;
static vector<ll> mc;      // mc[i] = cost of removing number i (1-indexed)

static ll baseArr[16];     // baseArr[j] = r * 3^j : base value of row j
static int rowW[16];       // rowW[j] = number of cells in row j

static vector<ll> dpCur, dpNext, costArr, BE, wbuf;

// For fixed r (number with all factors 2 and 3 removed), cell (i,j) is the
// number r*2^i*3^j. Every edge {a,2a,3a,4a} with strip(a)=r becomes the
// L-shape {(i,j),(i+1,j),(i+2,j),(i,j+1)}, existing iff 4*value <= n.
// DP over rows; state = full mask of the current row (constraints couple
// only adjacent rows). Transition uses: shapes anchored at row j need
// V[i]|V[i+1]|V[i+2]|S[i] for i <= Wj-3, handled by bucketing V masks by
// their all-zero-window set and a subset SOS minimum.
static ll solveGrid(ll r) {
    int rows = 0;
    for (ll v = r; v <= n; v *= 3) baseArr[rows++] = v;
    for (int j = 0; j < rows; j++) {
        int w = 0;
        while ((baseArr[j] << w) <= (ll)n) w++;
        rowW[j] = w;
    }
    int szCur = 1 << rowW[0];
    {
        ll b = baseArr[0];
        int W0 = rowW[0];
        for (int i = 0; i < W0; i++) wbuf[i] = mc[(size_t)(b << i)];
        dpCur[0] = 0;
        for (int S = 1; S < szCur; S++)
            dpCur[S] = dpCur[S & (S - 1)] + wbuf[__builtin_ctz(S)];
    }
    for (int j = 0; j + 1 < rows; j++) {
        int Wj = rowW[j];
        int Wn = rowW[j + 1];
        int szNext = 1 << Wn;
        int L = Wj - 3; // shapes anchored in row j have left column i <= L
        ll bs = baseArr[j + 1];
        for (int i = 0; i < Wn; i++) wbuf[i] = mc[(size_t)(bs << i)];
        costArr[0] = 0;
        for (int S = 1; S < szNext; S++)
            costArr[S] = costArr[S & (S - 1)] + wbuf[__builtin_ctz(S)];
        if (L >= 0) {
            int SZ = 1 << (L + 1);
            int maskZ = SZ - 1;
            fill(BE.begin(), BE.begin() + SZ, INF);
            // bucket dp values of row j by the set of all-zero windows
            for (int V = 0; V < szCur; V++) {
                int Z = (~(V | (V >> 1) | (V >> 2))) & maskZ;
                ll d = dpCur[V];
                if (d < BE[Z]) BE[Z] = d;
            }
            // BE[R] = min over V whose zero-windows all lie inside R
            for (int b = 0; b <= L; b++) {
                int step = 1 << b;
                for (int Z = step; Z < SZ; Z++)
                    if (Z & step) {
                        ll a2 = BE[Z ^ step];
                        if (a2 < BE[Z]) BE[Z] = a2;
                    }
            }
            for (int S = 0; S < szNext; S++)
                dpNext[S] = costArr[S] + BE[S & maskZ];
        } else {
            ll g = INF;
            for (int V = 0; V < szCur; V++) g = min(g, dpCur[V]);
            for (int S = 0; S < szNext; S++)
                dpNext[S] = costArr[S] + g;
        }
        swap(dpCur, dpNext);
        szCur = szNext;
    }
    ll best = INF;
    for (int S = 0; S < szCur; S++) best = min(best, dpCur[S]);
    return best;
}

static char ibuf[1 << 24];
static size_t ipos = 0, ilen = 0;

static inline int readInt() {
    while (ipos < ilen && (ibuf[ipos] < '0' || ibuf[ipos] > '9')) ipos++;
    int x = 0;
    while (ipos < ilen && ibuf[ipos] >= '0' && ibuf[ipos] <= '9')
        x = x * 10 + (ibuf[ipos++] - '0');
    return x;
}

int main() {
    ilen = fread(ibuf, 1, sizeof(ibuf), stdin);
    n = readInt();
    mc.assign((size_t)n + 1, 0);
    for (int i = 1; i <= n; i++) mc[i] = readInt();
    int N = n / 4;
    dpCur.assign((size_t)1 << 20, 0);
    dpNext.assign((size_t)1 << 20, 0);
    costArr.assign((size_t)1 << 20, 0);
    BE.assign((size_t)1 << 18, 0);
    wbuf.assign(32, 0);
    ll ans = 0;
    for (ll r = 1; r <= (ll)N; r++) {
        if (r % 2 == 0 || r % 3 == 0) continue;
        ans += solveGrid(r);
    }
    printf("%lld\n", ans);
    return 0;
}
