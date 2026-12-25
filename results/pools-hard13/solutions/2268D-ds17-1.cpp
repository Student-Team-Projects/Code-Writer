#include <iostream>
#include <algorithm>

using namespace std;

static const int MAXN = 1000005;

int p[MAXN];
int nxtArr[MAXN];
int childCnt[MAXN];

int stackPos[MAXN];
int stackVal[MAXN];
int stackSz[MAXN];
long long stackD[MAXN];

long long prefSz[MAXN];
int prefPar[MAXN];
int firstPar[MAXN];

int auxStack[MAXN];

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int T;
    cin >> T;

    while (T--) {
        int n;
        cin >> n;

        for (int i = 1; i <= n; ++i) {
            cin >> p[i];
        }

        // nxtArr[i] = first position j > i with p[j] > p[i]
        int topAux = 0;
        for (int i = n; i >= 1; --i) {
            while (topAux > 0 && p[auxStack[topAux]] < p[i]) {
                --topAux;
            }
            nxtArr[i] = (topAux > 0) ? auxStack[topAux] : 0;
            auxStack[++topAux] = i;
        }

        for (int i = 1; i <= n; ++i) {
            childCnt[i] = 0;
        }
        for (int i = 1; i <= n; ++i) {
            if (nxtArr[i] != 0) {
                ++childCnt[nxtArr[i]];
            }
        }

        int k = 0;
        const int INF = n + 1;

        prefSz[0] = 0;
        prefPar[0] = 0;
        firstPar[0] = INF;

        long long rightSum = 0;

        for (int j = 1; j <= n; ++j) {
            int m = j - 1;

            if (m >= 1) {
                int x = p[j];

                // Stack values decrease. Find q = number of stack values > x.
                int lo = 1;
                int hi = k + 1;
                while (lo < hi) {
                    int mid = (lo + hi) >> 1;
                    if (stackVal[mid] > x) {
                        lo = mid + 1;
                    } else {
                        hi = mid;
                    }
                }
                int q = lo - 1;

                // First reachable suffix-maximum component.
                int r = firstPar[q];
                if (r == INF) {
                    if (q < k) {
                        r = q + 1;
                    } else {
                        r = 0;
                    }
                }

                if (r != 0) {
                    int cR = (stackVal[r] < x) ? 1 : 2;

                    long long contrib = 1LL * cR * stackSz[r] + stackD[r];

                    if (cR == 1) {
                        int positionsAfter = m - stackPos[r];
                        int rootsAfter = k - r;
                        contrib += 2LL * positionsAfter - rootsAfter;
                    } else {
                        int sIdx = (q < k) ? (q + 1) : (k + 1);

                        int left = r + 1;
                        int right = sIdx - 1;
                        if (left <= right) {
                            long long sumSz = prefSz[right] - prefSz[r];
                            int cntPar = prefPar[right] - prefPar[r];
                            contrib += 3LL * sumSz - cntPar;
                        }

                        // First component that can jump directly to j.
                        if (sIdx <= k) {
                            int posS = stackPos[sIdx];
                            long long szS = stackSz[sIdx];
                            int c1cnt = childCnt[posS];

                            contrib += 3LL * szS - 2 - c1cnt;

                            int positionsAfterS = m - posS;
                            int rootsAfterS = k - sIdx;
                            contrib += 2LL * positionsAfterS - rootsAfterS;
                        }
                    }

                    rightSum += contrib;
                }
            }

            // Insert j into the monotonic stack of suffix maxima.
            long long sumSzPopped = 0;
            int cntPopped = 0;
            long long lastD = 0;
            int lastSz = 0;

            while (k > 0 && stackVal[k] < p[j]) {
                sumSzPopped += stackSz[k];
                ++cntPopped;
                lastD = stackD[k];
                lastSz = stackSz[k];
                --k;
            }

            long long dNew = 0;
            if (cntPopped > 0) {
                long long szL = lastSz;
                long long dL = lastD;

                // Leftmost popped component is special;
                // every other popped component is capped by using a left move
                // to the already processed previous part.
                dNew = dL + szL +
                       (2LL * (sumSzPopped - szL) - (cntPopped - 1));
            }

            int prevPos = (k > 0) ? stackPos[k] : 0;
            int szNew = j - prevPos;

            ++k;
            stackPos[k] = j;
            stackVal[k] = p[j];
            stackSz[k] = szNew;
            stackD[k] = dNew;

            prefSz[k] = prefSz[k - 1] + szNew;

            int par = (nxtArr[j] != 0) ? 1 : 0;
            prefPar[k] = prefPar[k - 1] + par;

            firstPar[k] = firstPar[k - 1];
            if (firstPar[k] == INF && par != 0) {
                firstPar[k] = k;
            }
        }

        long long answer = 1LL * n * (n - 1) / 2 + rightSum;
        cout << answer << '\n';
    }

    return 0;
}
