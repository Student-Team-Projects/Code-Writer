#include <cstdio>
#include <vector>
#include <algorithm>
#include <cstdint>

struct Rec {
    int d;
    int pos;
    long long a;
};

static void radixSort(std::vector<Rec>& arr, std::vector<Rec>& tmp) {
    int sz = static_cast<int>(arr.size());
    if (sz == 0) return;

    tmp.resize(static_cast<std::size_t>(sz));

    const int BUCKETS = 1 << 16;
    std::vector<int> count(static_cast<std::size_t>(BUCKETS));

    // Sort by a = b_i - d * i using signed-to-unsigned transformation.
    for (int shift = 0; shift < 64; shift += 16) {
        std::fill(count.begin(), count.end(), 0);

        for (int idx = 0; idx < sz; ++idx) {
            std::uint64_t ua =
                static_cast<std::uint64_t>(arr[idx].a) ^ (1ULL << 63);
            int digit = static_cast<int>((ua >> shift) & 0xFFFFULL);
            ++count[digit];
        }

        int pos = 0;
        for (int bucket = 0; bucket < BUCKETS; ++bucket) {
            int cur = count[bucket];
            count[bucket] = pos;
            pos += cur;
        }

        for (int idx = 0; idx < sz; ++idx) {
            std::uint64_t ua =
                static_cast<std::uint64_t>(arr[idx].a) ^ (1ULL << 63);
            int digit = static_cast<int>((ua >> shift) & 0xFFFFULL);
            tmp[static_cast<std::size_t>(count[digit])] = arr[idx];
            ++count[digit];
        }

        arr.swap(tmp);
    }

    // Sort by d, keeping the previous a-order stable inside equal d.
    for (int shift = 0; shift < 32; shift += 16) {
        std::fill(count.begin(), count.end(), 0);

        for (int idx = 0; idx < sz; ++idx) {
            std::uint32_t ud =
                static_cast<std::uint32_t>(arr[idx].d) ^ 0x80000000u;
            int digit = static_cast<int>((ud >> shift) & 0xFFFFu);
            ++count[digit];
        }

        int pos = 0;
        for (int bucket = 0; bucket < BUCKETS; ++bucket) {
            int cur = count[bucket];
            count[bucket] = pos;
            pos += cur;
        }

        for (int idx = 0; idx < sz; ++idx) {
            std::uint32_t ud =
                static_cast<std::uint32_t>(arr[idx].d) ^ 0x80000000u;
            int digit = static_cast<int>((ud >> shift) & 0xFFFFu);
            tmp[static_cast<std::size_t>(count[digit])] = arr[idx];
            ++count[digit];
        }

        arr.swap(tmp);
    }
}

int main() {
    int T;
    if (scanf("%d", &T) != 1) return 0;

    while (T--) {
        int n, m;
        if (scanf("%d%d", &n, &m) != 2) return 0;

        std::vector<int> b(n);
        for (int i = 0; i < n; ++i) {
            if (scanf("%d", &b[i]) != 1) return 0;
        }

        // With n-1 corrections we can keep one value and make the whole array steady.
        if (m >= n - 1) {
            printf("%d\n", n);
            continue;
        }

        int ans = m + 1; // Always achievable by keeping one value in m+1 days.

        long long maxNeighborLL =
            std::min<long long>(n - 1, 2LL * (m + 1));
        int maxNeighbor = static_cast<int>(maxNeighborLL);

        long long upperLL = 1LL * n * maxNeighbor;
        std::vector<Rec> recs;
        recs.reserve(static_cast<std::size_t>(upperLL));

        std::vector<int> slopes;
        slopes.reserve(static_cast<std::size_t>(maxNeighbor));

        int radius = m + 1;

        for (int i = 0; i < n; ++i) {
            slopes.clear();

            int left = std::max(0, i - radius);
            int right = std::min(n - 1, i + radius);

            for (int j = left; j <= right; ++j) {
                if (j == i) continue;

                long long delta = static_cast<long long>(b[j]) - b[i];
                int dist = j - i;

                if (delta % dist == 0) {
                    int d = static_cast<int>(delta / dist);
                    slopes.push_back(d);
                }
            }

            if (slopes.empty()) continue;

            std::sort(slopes.begin(), slopes.end());

            std::size_t p = 0;
            while (p < slopes.size()) {
                int d = slopes[p];
                long long a = static_cast<long long>(b[i]) -
                              static_cast<long long>(d) * i;

                recs.push_back(Rec{d, i, a});

                ++p;
                while (p < slopes.size() && slopes[p] == d) ++p;
            }
        }

        if (!recs.empty()) {
            std::vector<Rec> tmp;
            radixSort(recs, tmp);

            int total = static_cast<int>(recs.size());
            int start = 0;

            while (start < total) {
                int end = start + 1;
                int keyD = recs[start].d;
                long long keyA = recs[start].a;

                while (end < total &&
                       recs[end].d == keyD &&
                       recs[end].a == keyA) {
                    ++end;
                }

                int groupSize = end - start;
                int L = start;

                for (int R = start; R < end; ++R) {
                    while (true) {
                        int idxL = L - start;
                        int idxR = R - start;
                        int pR = recs[R].pos;
                        int pL = recs[L].pos;

                        int bad = pR - pL - (idxR - idxL);
                        if (bad <= m) break;
                        ++L;
                    }

                    int idxL = L - start;
                    int idxR = R - start;
                    int pR = recs[R].pos;
                    int pL = recs[L].pos;

                    int bad = pR - pL - (idxR - idxL);
                    int remaining = m - bad;

                    int leftGap;
                    if (idxL > 0) {
                        leftGap = pL - (recs[L - 1].pos + 1);
                    } else {
                        leftGap = pL;
                    }

                    int rightGap;
                    if (idxR + 1 < groupSize) {
                        rightGap = (recs[R + 1].pos - 1) - pR;
                    } else {
                        rightGap = (n - 1) - pR;
                    }

                    int extraCap = leftGap + rightGap;
                    int extra = std::min(remaining, extraCap);

                    int len = pR - pL + 1 + extra;
                    if (len > ans) ans = len;
                }

                start = end;
            }
        }

        printf("%d\n", ans);
    }

    return 0;
}
