#include <iostream>
#include <vector>
#include <algorithm>
#include <cstdint>

static const int INF = 1000000;

static void insertFirst(const int* a, int idx, int end, int cnt, int x, int limit,
                        std::vector<int>& keys, std::vector<unsigned char>& vals, int mask) {
    if (cnt > limit) return;

    if (idx == end) {
        unsigned int h = static_cast<unsigned int>(x) * 2654435761u;
        int pos = static_cast<int>(h & static_cast<unsigned int>(mask));

        while (keys[pos] != -1 && keys[pos] != x) {
            pos = (pos + 1) & mask;
        }

        if (keys[pos] == -1) {
            keys[pos] = x;
            vals[pos] = static_cast<unsigned char>(cnt);
        } else if (static_cast<int>(vals[pos]) > cnt) {
            vals[pos] = static_cast<unsigned char>(cnt);
        }
        return;
    }

    insertFirst(a, idx + 1, end, cnt, x, limit, keys, vals, mask);
    insertFirst(a, idx + 1, end, cnt + 1, x ^ a[idx], limit, keys, vals, mask);
}

static void querySecond(const int* a, int idx, int end, int cnt, int x, int limit,
                        int target, const std::vector<int>& keys,
                        const std::vector<unsigned char>& vals, int mask, int& best) {
    if (cnt >= best || cnt > limit) return;

    if (idx == end) {
        int need = target ^ x;
        unsigned int h = static_cast<unsigned int>(need) * 2654435761u;
        int pos = static_cast<int>(h & static_cast<unsigned int>(mask));

        while (keys[pos] != -1) {
            if (keys[pos] == need) {
                int total = cnt + static_cast<int>(vals[pos]);
                if (total < best && total <= limit) {
                    best = total;
                }
                break;
            }
            pos = (pos + 1) & mask;
        }
        return;
    }

    querySecond(a, idx + 1, end, cnt, x, limit, target, keys, vals, mask, best);

    if (cnt + 1 < best) {
        querySecond(a, idx + 1, end, cnt + 1, x ^ a[idx], limit,
                    target, keys, vals, mask, best);
    }
}

// Minimum number of elements from a[0..len-1] whose XOR equals target,
// searching only for sizes <= limit.
static int minSubsetXor(const int* a, int len, int target, int limit) {
    if (target == 0) return 0;
    if (limit <= 0) return INF;

    int h1 = len / 2;
    int h2 = len - h1;

    int maxK = std::min(h1, limit);
    long long subsetCount = 0;
    long long comb = 1;

    for (int k = 0; k <= maxK; ++k) {
        if (k > 0) {
            comb = comb * (h1 - k + 1) / k;
        }
        subsetCount += comb;
    }

    int tableSize = 1;
    while (static_cast<long long>(tableSize) < subsetCount * 2 + 10) {
        tableSize <<= 1;
    }

    std::vector<int> keys(tableSize, -1);
    std::vector<unsigned char> vals(tableSize, 0);
    int mask = tableSize - 1;

    insertFirst(a, 0, h1, 0, 0, limit, keys, vals, mask);

    int best = limit + 1;
    const int* b = a + h1;
    querySecond(b, 0, h2, 0, 0, limit, target, keys, vals, mask, best);

    if (best <= limit) return best;
    return INF;
}

static int solveCorridor(const std::vector<int>& c) {
    int n = static_cast<int>(c.size());

    for (int i = 0; i < n; ++i) {
        if (c[i] == 0) return 0;
    }

    int basis[25] = {};
    int rank = 0;

    for (int i = 0; i < n; ++i) {
        int y = c[i];
        for (int b = 24; b >= 0; --b) {
            if (((y >> b) & 1) == 0) continue;

            if (basis[b] != 0) {
                y ^= basis[b];
            } else {
                basis[b] = y;
                ++rank;
                break;
            }
        }
    }

    if (rank == n) return -1;

    int best = 2 * rank - 1;

    std::vector<int> pref(n + 1, 0);
    for (int i = 0; i < n; ++i) {
        pref[i + 1] = pref[i] ^ c[i];
    }

    for (int m = 1; m <= n && m <= best; ++m) {
        if (best == 1) break;

        for (int L = 0; L + m <= n; ++L) {
            if (m > best) break;

            int R = L + m - 1;
            int totalXor = pref[R + 1] ^ pref[L];

            if (totalXor == 0) {
                int cand = m - 1;
                if (cand < best) best = cand;
                if (best == 1) break;
                continue;
            }

            if (m <= 25) {
                int localBasis[25] = {};
                int localRank = 0;

                for (int i = L; i <= R; ++i) {
                    int y = c[i];
                    for (int b = 24; b >= 0; --b) {
                        if (((y >> b) & 1) == 0) continue;

                        if (localBasis[b] != 0) {
                            y ^= localBasis[b];
                        } else {
                            localBasis[b] = y;
                            ++localRank;
                            break;
                        }
                    }
                }

                if (localRank == m) continue;
            }

            int limit = best - m;
            if (limit > m - 1) limit = m - 1;
            if (limit <= 0) continue;

            int d = minSubsetXor(c.data() + L, m, totalXor, limit);

            if (d <= limit) {
                int cand = m + d - 1;
                if (cand < best) best = cand;
                if (best == 1) break;
            }
        }
    }

    return best;
}

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    int q;
    std::cin >> q;

    while (q-- > 0) {
        int n;
        std::cin >> n;

        std::vector<int> c(n);
        for (int i = 0; i < n; ++i) {
            std::cin >> c[i];
        }

        std::cout << solveCorridor(c) << '\n';
    }

    return 0;
}
