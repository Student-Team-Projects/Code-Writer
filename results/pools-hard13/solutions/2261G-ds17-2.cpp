#include <iostream>
#include <vector>

using namespace std;

struct Group {
    int O;   // OR of zero-masks on this interval
    int L;   // left endpoint l
    int R;   // right endpoint l
};

struct Node {
    int ch[2];
    int cnt;
};

struct PersistentTrie {
    vector<Node> tr;

    explicit PersistentTrie(int n = 0) {
        tr.reserve((size_t)n * 26 + 5);
        Node root;
        root.ch[0] = root.ch[1] = 0;
        root.cnt = 0;
        tr.push_back(root);
    }

    int update(int prev, int bit, int val) {
        int cur = (int)tr.size();
        tr.push_back(tr[prev]);
        tr[cur].cnt++;

        if (bit < 0) return cur;

        int b = (val >> bit) & 1;
        int prevChild = tr[prev].ch[b];
        int newChild = update(prevChild, bit - 1, val);
        tr[cur].ch[b] = newChild;
        return cur;
    }

    long long query(int rootR, int rootL, int C, int keepMask) const {
        long long res = 0;
        int uR = rootR;
        int uL = rootL;

        for (int b = 24; b >= 0; --b) {
            int cb = (C >> b) & 1;
            int diffR = tr[uR].ch[cb ^ 1];
            int diffL = tr[uL].ch[cb ^ 1];
            int cnt = tr[diffR].cnt - tr[diffL].cnt;

            if (cnt != 0) {
                int lowMask = (1 << (b + 1)) - 1;
                int contrib = keepMask & ~lowMask;
                res += 1LL * cnt * contrib;
            }

            uR = tr[uR].ch[cb];
            uL = tr[uL].ch[cb];
        }

        int cntRem = tr[uR].cnt - tr[uL].cnt;
        res += 1LL * cntRem * keepMask;
        return res;
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    const int ALL = (1 << 25) - 1;

    int T;
    cin >> T;

    while (T--) {
        int n;
        cin >> n;

        vector<int> z(n + 1);
        vector<int> pz(n + 1, 0);

        for (int i = 1; i <= n; ++i) {
            int a;
            cin >> a;
            z[i] = ALL ^ a;                 // bits where a[i] is zero
            pz[i] = pz[i - 1] ^ z[i];       // prefix XOR of zero-masks
        }

        PersistentTrie trie(n);

        vector<int> roots[2];
        roots[0].reserve(n / 2 + 2);
        roots[1].reserve(n / 2 + 2);
        roots[0].push_back(0);
        roots[1].push_back(0);

        for (int p = 0; p < n; ++p) {
            int t = p & 1;
            int nr = trie.update(roots[t].back(), 24, pz[p]);
            roots[t].push_back(nr);
        }

        vector<int> pref0(n + 1), pref1(n + 1);
        pref0[0] = pref1[0] = 0;

        for (int x = 0; x < n; ++x) {
            pref0[x + 1] = pref0[x];
            pref1[x + 1] = pref1[x];

            if ((x & 1) == 0) {
                ++pref0[x + 1];
            } else {
                ++pref1[x + 1];
            }
        }

        long long answer = 0;

        vector<Group> groups;
        vector<Group> nxt;
        groups.reserve(64);
        nxt.reserve(64);

        for (int r = 1; r <= n; ++r) {
            nxt.clear();

            int zr = z[r];

            for (const Group &g : groups) {
                int newO = g.O | zr;

                if (!nxt.empty() && nxt.back().O == newO) {
                    nxt.back().R = g.R;
                } else {
                    nxt.push_back({newO, g.L, g.R});
                }
            }

            if (!nxt.empty() && nxt.back().O == zr) {
                nxt.back().R = r;
            } else {
                nxt.push_back({zr, r, r});
            }

            int K = pz[r];
            int targetParity = (r - 1) & 1;

            vector<int> &curRoots = roots[targetParity];
            int *pref = (targetParity == 0 ? pref0.data() : pref1.data());

            for (const Group &g : nxt) {
                int Lp = g.L - 1;
                int Rp = g.R - 1;

                int leftIdx = pref[Lp];
                int rightIdx = pref[Rp + 1];

                if (leftIdx == rightIdx) continue;

                int rootR = curRoots[rightIdx];
                int rootL = curRoots[leftIdx];

                int C = K ^ g.O;
                int keepMask = ALL ^ g.O;

                answer += trie.query(rootR, rootL, C, keepMask);
            }

            groups.swap(nxt);
        }

        cout << answer << '\n';
    }

    return 0;
}
