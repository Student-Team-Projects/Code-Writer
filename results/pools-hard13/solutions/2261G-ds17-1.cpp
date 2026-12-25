#include <iostream>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <utility>

struct CountHash {
    int cap;
    int mask;
    std::vector<int> keys;
    std::vector<int> counts;

    explicit CountHash(int maxItems = 0) {
        init(maxItems);
    }

    void init(int maxItems) {
        cap = 1;
        int need = 2 * maxItems + 10;
        while (cap < need) cap <<= 1;
        mask = cap - 1;
        keys.assign(cap, -1);
        counts.assign(cap, 0);
    }

    void clear() {
        std::fill(keys.begin(), keys.end(), -1);
    }

    inline uint32_t hashKey(int key) const {
        uint32_t h = static_cast<uint32_t>(key);
        h ^= h >> 16;
        h *= 0x7feb352du;
        h ^= h >> 15;
        return h & static_cast<uint32_t>(mask);
    }

    inline void inc(int key) {
        int idx = static_cast<int>(hashKey(key));
        while (true) {
            int k = keys[idx];
            if (k == key) {
                ++counts[idx];
                return;
            }
            if (k == -1) {
                keys[idx] = key;
                counts[idx] = 1;
                return;
            }
            idx = (idx + 1) & mask;
        }
    }

    inline int get(int key) const {
        int idx = static_cast<int>(hashKey(key));
        while (true) {
            int k = keys[idx];
            if (k == key) return counts[idx];
            if (k == -1) return 0;
            idx = (idx + 1) & mask;
        }
    }
};

struct Event {
    uint32_t code;
    int next;
};

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    int T;
    std::cin >> T;

    while (T--) {
        int n;
        std::cin >> n;

        std::vector<int> a(n);
        std::vector<int> pref(n + 1, 0);

        int maxA = 0;
        int orAll = 0;

        for (int i = 0; i < n; ++i) {
            std::cin >> a[i];
            maxA = std::max(maxA, a[i]);
            orAll |= a[i];
            pref[i + 1] = pref[i] ^ a[i];
        }

        if (maxA == 0) {
            std::cout << 0 << '\n';
            continue;
        }

        int maxBit = 31 - __builtin_clz(static_cast<unsigned>(maxA));

        std::vector<int> intervalA;
        std::vector<int> intervalL;
        intervalA.reserve(static_cast<size_t>(n) * (maxBit + 2) + 5);
        intervalL.reserve(static_cast<size_t>(n) * (maxBit + 2) + 5);

        std::vector<int> start(n + 2), finish(n + 2);

        std::vector<std::pair<int, int>> cur;
        std::vector<std::pair<int, int>> nxt;
        cur.reserve(maxBit + 3);
        nxt.reserve(maxBit + 3);

        for (int r = 1; r <= n; ++r) {
            int x = a[r - 1];

            nxt.clear();

            for (const auto &p : cur) {
                int v = p.first & x;
                if (nxt.empty() || nxt.back().first != v) {
                    nxt.push_back({v, p.second});
                }
            }

            if (nxt.empty() || nxt.back().first != x) {
                nxt.push_back({x, r - 1});
            }

            cur.swap(nxt);

            start[r] = static_cast<int>(intervalA.size());

            for (const auto &p : cur) {
                intervalA.push_back(p.first);
                intervalL.push_back(p.second);
            }

            finish[r] = static_cast<int>(intervalA.size());
        }

        std::vector<int> head(n + 1, -1);
        std::vector<Event> events;
        events.reserve(intervalA.size() * 2 + 10);

        CountHash hash;
        hash.init(n + 2);

        long long answer = 0;

        for (int q = 0; q <= maxBit; ++q) {
            if (((orAll >> q) & 1) == 0) continue;

            std::fill(head.begin(), head.end(), -1);
            events.clear();

            int weight = 1 << q;

            for (int r = 1; r <= n; ++r) {
                int pr = pref[r] >> q;
                int s = start[r];
                int e = finish[r];

                for (int idx = s; idx < e; ++idx) {
                    int A = intervalA[idx];

                    if (((A >> q) & 1) != 0) {
                        int L = intervalL[idx];
                        int R;

                        if (idx + 1 < e) {
                            R = intervalL[idx + 1] - 1;
                        } else {
                            R = r - 1;
                        }

                        int target = pr ^ (A >> q);

                        events.push_back({static_cast<uint32_t>(target), head[R]});
                        head[R] = static_cast<int>(events.size()) - 1;

                        if (L > 0) {
                            int pos = L - 1;
                            uint32_t negCode =
                                static_cast<uint32_t>(target) | 0x80000000u;
                            events.push_back({negCode, head[pos]});
                            head[pos] = static_cast<int>(events.size()) - 1;
                        }
                    }
                }
            }

            hash.clear();

            long long current = 0;

            for (int x = 0; x <= n; ++x) {
                hash.inc(pref[x] >> q);

                for (int eidx = head[x]; eidx != -1; eidx = events[eidx].next) {
                    uint32_t code = events[eidx].code;
                    int target = static_cast<int>(code & 0x7fffffffu);
                    int cnt = hash.get(target);

                    if ((code & 0x80000000u) != 0) {
                        current -= cnt;
                    } else {
                        current += cnt;
                    }
                }
            }

            answer += current * static_cast<long long>(weight);
        }

        std::cout << answer << '\n';
    }

    return 0;
}
