#include <iostream>
#include <vector>
#include <algorithm>
#include <cstdint>

using std::cin;
using std::cout;
using std::vector;

static const int INF = 1000000;

class CorridorSolver {
public:
    int n;
    vector<unsigned int> c;
    vector<unsigned int> pref;

    // Temporary containers for meet-in-the-middle.
    vector<std::uint32_t> codes;
    vector<unsigned int> ux;
    vector<unsigned char> us;

    void genSubsets(int pos, int end, unsigned int xr, int cnt, int B) {
        if (pos == end) {
            codes.push_back((static_cast<std::uint32_t>(xr) << 6) |
                            static_cast<std::uint32_t>(cnt));
            return;
        }

        genSubsets(pos + 1, end, xr, cnt, B);
        if (cnt < B) {
            genSubsets(pos + 1, end, xr ^ c[pos], cnt + 1, B);
        }
    }

    void searchRight(int pos, int end, unsigned int xr, int cnt,
                     int B, unsigned int target, int &best) {
        if (cnt >= best) return;

        if (pos == end) {
            unsigned int need = target ^ xr;

            vector<unsigned int>::iterator it =
                std::lower_bound(ux.begin(), ux.end(), need);

            if (it != ux.end() && *it == need) {
                int idx = static_cast<int>(it - ux.begin());
                int leftSize = static_cast<int>(us[static_cast<std::size_t>(idx)]);
                int total = cnt + leftSize;
                if (total < best && total <= B) {
                    best = total;
                }
            }
            return;
        }

        searchRight(pos + 1, end, xr, cnt, B, target, best);
        if (cnt < B) {
            searchRight(pos + 1, end, xr ^ c[pos], cnt + 1, B, target, best);
        }
    }

    // Minimum number of elements from c[l..r) whose XOR is target,
    // with the number of chosen elements bounded by B.
    int minOmit(int l, int r, unsigned int target, int B) {
        if (target == 0) return 0;
        if (B < 0) return INF;

        int m = r - l;
        if (m == 0 || B == 0) return INF;

        if (B > m) B = m;
        if (B <= 0) return INF;

        int mid = l + m / 2;

        codes.clear();
        genSubsets(l, mid, 0, 0, B);
        std::sort(codes.begin(), codes.end());

        ux.clear();
        us.clear();

        for (std::size_t i = 0; i < codes.size(); ++i) {
            unsigned int x = static_cast<unsigned int>(codes[i] >> 6);
            int s = static_cast<int>(codes[i] & 63u);

            if (ux.empty() || ux.back() != x) {
                ux.push_back(x);
                us.push_back(static_cast<unsigned char>(s));
            }
        }

        int best = B + 1;
        searchRight(mid, r, 0, 0, B, target, best);

        if (best <= B) return best;
        return INF;
    }

    int solve(int rank) {
        pref.assign(static_cast<std::size_t>(n) + 1, 0);
        for (int i = 0; i < n; ++i) {
            pref[static_cast<std::size_t>(i) + 1] =
                pref[static_cast<std::size_t>(i)] ^ c[static_cast<std::size_t>(i)];
        }

        // A valid upper bound obtained from any r+1 initial elements.
        int ans = 2 * rank - 1;

        for (int d = 1; d < ans && d < n; ++d) {
            for (int L = 0; L + d < n; ++L) {
                int R = L + d;
                unsigned int target =
                    pref[static_cast<std::size_t>(R) + 1] ^
                    pref[static_cast<std::size_t>(L)];

                // Taking the whole interval gives a zero XOR subset.
                if (target == 0) {
                    return d;
                }

                int B = ans - d - 1;
                if (B < 0) break;

                int interiorSize = d - 1;
                if (interiorSize <= 0) continue;

                if (B > interiorSize) B = interiorSize;
                if (B <= 0) continue;

                int z = minOmit(L + 1, R, target, B);
                if (z != INF) {
                    int cost = d + z;
                    if (cost < ans) {
                        ans = cost;
                    }
                }
            }
        }

        return ans;
    }
};

int getRank(const vector<unsigned int> &a) {
    unsigned int basis[25] = {};
    int rank = 0;

    for (std::size_t i = 0; i < a.size(); ++i) {
        unsigned int v = a[i];

        for (int b = 24; b >= 0; --b) {
            if (((v >> b) & 1u) != 0u) {
                if (basis[b] == 0u) {
                    basis[b] = v;
                    ++rank;
                    break;
                } else {
                    v ^= basis[b];
                }
            }
        }
    }

    return rank;
}

int main() {
    std::ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int q;
    cin >> q;

    while (q-- > 0) {
        int n;
        cin >> n;

        vector<unsigned int> a(static_cast<std::size_t>(n));
        bool hasZero = false;

        for (int i = 0; i < n; ++i) {
            cin >> a[static_cast<std::size_t>(i)];
            if (a[static_cast<std::size_t>(i)] == 0u) {
                hasZero = true;
            }
        }

        if (hasZero) {
            cout << 0 << '\n';
            continue;
        }

        int rank = getRank(a);

        if (rank == n) {
            cout << -1 << '\n';
            continue;
        }

        CorridorSolver solver;
        solver.n = n;
        solver.c = a;

        int answer = solver.solve(rank);
        cout << answer << '\n';
    }

    return 0;
}
