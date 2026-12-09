#include <iostream>
#include <vector>
#include <algorithm>
#include <bitset>
#include <cstdint>

using namespace std;

static const int INF_COST = 1000000;

/*
  Generate all subsets of a, using at most maxCnt elements.
  Each state is packed as (xorValue << 5) | count.
  Counts are at most 24, so 5 bits are enough.
*/
static void gen_pairs_rec(const vector<int>& a, int start, int x, int cnt,
                          int maxCnt, vector<uint32_t>& out) {
    out.push_back((static_cast<uint32_t>(x) << 5) | static_cast<uint32_t>(cnt));
    if (cnt == maxCnt) return;

    for (int i = start; i < static_cast<int>(a.size()); ++i) {
        gen_pairs_rec(a, i + 1, x ^ a[i], cnt + 1, maxCnt, out);
    }
}

/*
  Enumerate subsets of b with at most maxCnt elements and try to complete
  the target using an already generated subset from the first half.
*/
static void query_pairs_rec(const vector<int>& b, int start, int x, int cnt,
                            int maxCnt, int target,
                            const vector<uint32_t>& packed,
                            int limit, int& best) {
    if (best == 1) return;

    int rem = target ^ x;
    uint32_t key = (static_cast<uint32_t>(rem) << 5);
    auto it = lower_bound(packed.begin(), packed.end(), key);

    if (it != packed.end() && static_cast<int>(*it >> 5) == rem) {
        int cntA = static_cast<int>(*it & 31u);
        int total = cntA + cnt;
        if (total < best && total <= limit) {
            best = total;
            if (best == 1) return;
        }
    }

    if (cnt == maxCnt) return;

    for (int i = start; i < static_cast<int>(b.size()); ++i) {
        query_pairs_rec(b, i + 1, x ^ b[i], cnt + 1, maxCnt,
                        target, packed, limit, best);
        if (best == 1) return;
    }
}

/*
  Minimum number (at most limit) of distinct values from vals whose XOR is target.
  Returns INF_COST if impossible within limit.
*/
static int min_excluded(const vector<int>& vals, int target, int limit) {
    if (target == 0) return 0;
    if (limit <= 0 || vals.empty()) return INF_COST;

    int m = static_cast<int>(vals.size());
    int mid = m / 2;

    vector<int> left(vals.begin(), vals.begin() + mid);
    vector<int> right(vals.begin() + mid, vals.end());

    int maxLeft = min(limit, static_cast<int>(left.size()));
    vector<uint32_t> packed;
    gen_pairs_rec(left, 0, 0, 0, maxLeft, packed);
    sort(packed.begin(), packed.end());

    int best = INF_COST;
    int maxRight = min(limit, static_cast<int>(right.size()));
    query_pairs_rec(right, 0, 0, 0, maxRight, target, packed, limit, best);

    return best;
}

static int solve_case(int n, const vector<int>& c) {
    // If zero is already present.
    for (int v : c) {
        if (v == 0) return 0;
    }

    /*
      A zero sensor can only be obtained as XOR of some non-empty subset
      of the original codes. First find one such subset to get an upper bound.
    */
    int best = INF_COST;
    vector<int> basisVal(25, -1);
    vector<bitset<100>> basisMask(25);

    bool foundDependency = false;

    for (int i = 0; i < n; ++i) {
        int x = c[i];
        bitset<100> mask;
        mask.set(i);

        bool inserted = false;

        for (int b = 24; b >= 0; --b) {
            if ((x >> b) & 1) {
                if (basisVal[b] != -1) {
                    x ^= basisVal[b];
                    mask ^= basisMask[b];
                } else {
                    basisVal[b] = x;
                    basisMask[b] = mask;
                    inserted = true;
                    break;
                }
            }
        }

        if (!inserted) {
            foundDependency = true;

            int mn = n;
            int mx = -1;
            int cnt = 0;

            for (int j = 0; j < n; ++j) {
                if (mask.test(j)) {
                    mn = min(mn, j);
                    mx = max(mx, j);
                    ++cnt;
                }
            }

            int cost = 2 * (mx - mn) - (cnt - 1);
            best = min(best, cost);
            break;
        }
    }

    if (!foundDependency) return -1;

    vector<int> prefix(n + 1, 0);
    for (int i = 0; i < n; ++i) {
        prefix[i + 1] = prefix[i] ^ c[i];
    }

    /*
      If a zero subset S has minimum index l and maximum index r, let
      s = r - l and let d be the number of elements inside (l, r) that
      are not used by S. Then the required number of operations is s + d.

      For a fixed interval [l, r], the excluded interior elements must XOR
      to XOR(c[l..r]). We try to find the minimum such d.
    */
    for (int s = 1; s < best; ++s) {
        for (int l = 0; l + s < n; ++l) {
            if (s >= best) break;

            int limit = best - 1 - s;
            if (limit < 0) break;

            int r = l + s;
            int target = prefix[r + 1] ^ prefix[l];

            if (target == 0) {
                // Using the whole interval gives cost s, which is now optimal.
                return s;
            }

            if (limit == 0) continue;

            vector<int> vals;
            vals.reserve(r - l - 1);

            for (int i = l + 1; i < r; ++i) {
                vals.push_back(c[i]);
            }

            sort(vals.begin(), vals.end());
            vals.erase(unique(vals.begin(), vals.end()), vals.end());

            int d = min_excluded(vals, target, limit);
            if (d <= limit) {
                int candidate = s + d;
                if (candidate < best) best = candidate;
            }
        }
    }

    return best;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int corridors;
    cin >> corridors;

    while (corridors--) {
        int n;
        cin >> n;

        vector<int> c(n);
        for (int i = 0; i < n; ++i) {
            cin >> c[i];
        }

        cout << solve_case(n, c) << '\n';
    }

    return 0;
}
