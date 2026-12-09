#include <algorithm>
#include <cstddef>
#include <iostream>
#include <utility>
#include <vector>

struct Entry {
    long long c;
    int d;
    int pos;
};

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    int t;
    std::cin >> t;

    while (t--) {
        int n, k;
        std::cin >> n >> k;

        std::vector<int> a(n);
        for (int i = 0; i < n; ++i) {
            std::cin >> a[i];
        }

        // Keeping any two elements and changing all others shows that every
        // subarray of length k + 2 can be made arithmetic.
        if (n <= k + 2) {
            std::cout << n << '\n';
            continue;
        }

        int answer = k + 2;

        std::vector<Entry> entries;
        long long estimate = 2LL * n * (k + 1);
        entries.reserve(static_cast<std::size_t>(estimate));

        std::vector<std::pair<int, int> > slopes;
        slopes.reserve(static_cast<std::size_t>(k + 1));

        for (int i = 0; i < n; ++i) {
            slopes.clear();

            int max_delta = std::min(k + 1, n - 1 - i);
            for (int delta = 1; delta <= max_delta; ++delta) {
                long long diff = static_cast<long long>(a[i + delta]) - a[i];
                if (diff % delta == 0) {
                    int d = static_cast<int>(diff / delta);
                    slopes.push_back(std::make_pair(d, i + delta));
                }
            }

            if (slopes.empty()) {
                continue;
            }

            std::sort(slopes.begin(), slopes.end());

            std::size_t p = 0;
            while (p < slopes.size()) {
                int d = slopes[p].first;
                int j = slopes[p].second;

                long long c = static_cast<long long>(a[i]) -
                              static_cast<long long>(d) * i;

                entries.push_back({c, d, i});
                entries.push_back({c, d, j});

                ++p;
                while (p < slopes.size() && slopes[p].first == d) {
                    ++p;
                }
            }
        }

        std::sort(entries.begin(), entries.end(),
                  [](const Entry& x, const Entry& y) {
                      if (x.c != y.c) {
                          return x.c < y.c;
                      }
                      if (x.d != y.d) {
                          return x.d < y.d;
                      }
                      return x.pos < y.pos;
                  });

        std::vector<int> good;
        good.reserve(static_cast<std::size_t>(n));

        std::size_t left = 0;
        const std::size_t total = entries.size();

        while (left < total) {
            std::size_t right = left + 1;

            while (right < total &&
                   entries[right].c == entries[left].c &&
                   entries[right].d == entries[left].d) {
                ++right;
            }

            good.clear();
            int last_pos = -1;

            for (std::size_t p = left; p < right; ++p) {
                int pos = entries[p].pos;
                if (pos != last_pos) {
                    good.push_back(pos);
                    last_pos = pos;
                }
            }

            int start = 0;
            int best_good = 0;
            const int m = static_cast<int>(good.size());

            for (int e = 0; e < m; ++e) {
                while (start <= e &&
                       good[e] - good[start] - (e - start) > k) {
                    ++start;
                }

                int count = e - start + 1;
                if (count > best_good) {
                    best_good = count;
                }
            }

            int candidate = k + best_good;
            if (candidate > n) {
                candidate = n;
            }
            if (candidate > answer) {
                answer = candidate;
            }

            if (answer == n) {
                break;
            }

            left = right;
        }

        std::cout << answer << '\n';
    }

    return 0;
}
