#include <cstdio>
#include <vector>
using namespace std;

class FastScanner {
    static const int BUFSIZE = 1 << 16;
    char buffer[BUFSIZE];
    int pos = 0;
    int len = 0;

    inline char readChar() {
        if (pos >= len) {
            len = static_cast<int>(fread(buffer, 1, BUFSIZE, stdin));
            pos = 0;
            if (len == 0) return 0;
        }
        return buffer[pos++];
    }

public:
    int nextInt() {
        char c = readChar();
        while (c <= ' ' && c != 0) c = readChar();
        int value = 0;
        while (c >= '0' && c <= '9') {
            value = value * 10 + (c - '0');
            c = readChar();
        }
        return value;
    }
};

int main() {
    FastScanner fs;
    int t = fs.nextInt();

    while (t--) {
        int n = fs.nextInt();

        vector<int> perm(n + 1);
        for (int i = 1; i <= n; ++i) {
            perm[i] = fs.nextInt();
        }

        // r[i] = nearest position to the right of i with a larger value.
        vector<int> r(n + 1, 0);
        vector<int> stk(n);
        int top = 0;

        for (int i = n; i >= 1; --i) {
            while (top > 0 && perm[stk[top - 1]] < perm[i]) {
                --top;
            }
            r[i] = (top > 0 ? stk[top - 1] : 0);
            stk[top++] = i;
        }

        // The earliest direct child of each node in the NGE forest.
        vector<int> firstChild(n + 1, 0);
        for (int i = 1; i <= n; ++i) {
            int par = r[i];
            if (par != 0 && firstChild[par] == 0) {
                firstChild[par] = i;
            }
        }

        vector<int> depth(n + 1, 0);
        vector<int> topN(n + 1, 0);
        vector<int> cntN(n + 1, 0);
        vector<long long> sumG(n + 1, 0);
        vector<long long> sumGD(n + 1, 0);
        vector<long long> sumDepth(n + 1, 0);

        // Parents always have larger indices, so decreasing order is bottom-up.
        for (int i = n; i >= 1; --i) {
            int par = r[i];
            if (par == 0) continue;

            depth[i] = depth[par] + 1;

            // An edge is "non-first" if it is not the first child edge of its parent.
            bool isNonFirst = (firstChild[par] != i);

            if (topN[par] != 0) {
                topN[i] = topN[par];
            } else if (isNonFirst) {
                topN[i] = i;
            }

            cntN[i] = cntN[par] + (isNonFirst ? 1 : 0);

            long long gap = static_cast<long long>(par) - i - 1;
            sumG[i] = sumG[par] + gap;
            sumGD[i] = sumGD[par] + gap * static_cast<long long>(depth[i]);
            sumDepth[i] = sumDepth[par] + depth[i];
        }

        // Every move to a smaller index can be done directly in one step.
        long long answer = 1LL * n * (n - 1) / 2;

        for (int s = 1; s <= n; ++s) {
            int par = r[s];
            if (par == 0) continue;

            // Targets strictly between s and its parent, plus the parent itself.
            answer += 2LL * (par - s - 1) + 1;

            int k = topN[par];

            if (k != 0) {
                int v = r[k];

                long long len = static_cast<long long>(depth[par]) - depth[v];
                long long totalN = static_cast<long long>(cntN[par]) - cntN[v];

                int parParent = r[par];
                int isNPar = (firstChild[parParent] != par) ? 1 : 0;
                long long nExcludingPar = totalN - isNPar;

                // Gaps between consecutive ancestors up to v, each costing 3.
                long long gapSum = static_cast<long long>(v) - par - len;
                answer += 3LL * gapSum;

                // Exact ancestor targets in this part.
                answer += 2 + 3 * (len - 1) - nExcludingPar;

                // Remaining path above v, where all edges are first-child edges.
                long long dv = depth[v];
                long long tail =
                    (4 + dv) * sumG[v] - sumGD[v]
                    + (3 + dv) * dv - sumDepth[v];
                answer += tail;
            } else {
                // No non-first edge exists on the path from par to its root.
                long long ds = depth[s];
                long long tail =
                    (ds + 2) * sumG[par] - sumGD[par]
                    + (ds + 1) * static_cast<long long>(depth[par])
                    - sumDepth[par];
                answer += tail;
            }
        }

        printf("%lld\n", answer);
    }

    return 0;
}
