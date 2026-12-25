#include <iostream>
#include <vector>
#include <algorithm>
#include <cstdint>

using namespace std;

static const int INF = 1000000000;

static bool inSpan(const vector<uint32_t>& arr, int left, int right, uint32_t target) {
    uint32_t basis[25] = {};

    for (int i = left; i < right; ++i) {
        uint32_t x = arr[i];
        for (int b = 24; b >= 0; --b) {
            if ((x >> b) & 1U) {
                if (basis[b] != 0U) {
                    x ^= basis[b];
                } else {
                    basis[b] = x;
                    break;
                }
            }
        }
    }

    uint32_t x = target;
    for (int b = 24; b >= 0; --b) {
        if ((x >> b) & 1U) {
            if (basis[b] == 0U) return false;
            x ^= basis[b];
        }
    }
    return true;
}

static void generateSubsets(
    const vector<uint32_t>& arr,
    int pos,
    int end,
    uint32_t xr,
    int cnt,
    int limit,
    vector<uint64_t>& out
) {
    if (cnt > limit) return;

    if (pos == end) {
        out.push_back((static_cast<uint64_t>(xr) << 8) | static_cast<uint64_t>(cnt));
        return;
    }

    generateSubsets(arr, pos + 1, end, xr, cnt, limit, out);
    generateSubsets(arr, pos + 1, end, xr ^ arr[pos], cnt + 1, limit, out);
}

static void querySubsets(
    const vector<uint32_t>& arr,
    int pos,
    int end,
    uint32_t xr,
    int cnt,
    int limit,
    uint32_t target,
    const vector<uint64_t>& table,
    int& best
) {
    if (cnt > limit || cnt >= best) return;

    if (pos == end) {
        uint32_t need = target ^ xr;
        uint64_t key = static_cast<uint64_t>(need) << 8;

        auto it = lower_bound(table.begin(), table.end(), key);
        if (it != table.end()) {
            uint32_t got = static_cast<uint32_t>(*it >> 8);
            if (got == need) {
                int total = cnt + static_cast<int>(*it & 255ULL);
                if (total <= limit && total < best) {
                    best = total;
                }
            }
        }
        return;
    }

    querySubsets(arr, pos + 1, end, xr, cnt, limit, target, table, best);
    querySubsets(arr, pos + 1, end, xr ^ arr[pos], cnt + 1, limit, target, table, best);
}

// Minimum number of elements from arr[left..right) whose XOR is target,
// but only counts not exceeding limit are considered.
static int minSubsetXor(
    const vector<uint32_t>& arr,
    int left,
    int right,
    uint32_t target,
    int limit
) {
    if (target == 0U) return 0;
    if (limit <= 0) return INF;

    int len = right - left;
    if (len == 0) return INF;

    int mid = left + len / 2;
    int rightLen = right - mid;

    vector<uint64_t> table;
    int reservePow = min(rightLen, 20);
    table.reserve(static_cast<size_t>(1) << reservePow);

    generateSubsets(arr, mid, right, 0U, 0, limit, table);
    sort(table.begin(), table.end());

    size_t w = 0;
    for (size_t i = 0; i < table.size(); ++i) {
        uint32_t curXor = static_cast<uint32_t>(table[i] >> 8);
        if (w == 0 || static_cast<uint32_t>(table[w - 1] >> 8) != curXor) {
            table[w++] = table[i];
        }
    }
    table.resize(w);

    int best = limit + 1;
    querySubsets(arr, left, mid, 0U, 0, limit, target, table, best);

    if (best <= limit) return best;
    return INF;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int t;
    cin >> t;

    while (t--) {
        int n;
        cin >> n;

        vector<uint32_t> a(n);
        bool hasZero = false;

        for (int i = 0; i < n; ++i) {
            cin >> a[i];
            if (a[i] == 0U) hasZero = true;
        }

        if (hasZero) {
            cout << 0 << '\n';
            continue;
        }

        vector<uint32_t> pref(n + 1, 0U);
        for (int i = 0; i < n; ++i) {
            pref[i + 1] = pref[i] ^ a[i];
        }

        int best = INF;

        // Any existing solution has a representation with span at most 25.
        // First find a good upper bound by checking all short spans.
        int maxInitial = min(n - 1, 25);

        for (int len = 0; len <= maxInitial && len < best; ++len) {
            if (len == 0) continue; // zero singleton was handled above

            for (int l = 0; l + len < n; ++l) {
                if (best <= len) break;

                int r = l + len;
                uint32_t total = pref[r + 1] ^ pref[l];

                // Interior positions are [l+1, r).
                if (!inSpan(a, l + 1, r, total)) continue;

                int removed;
                if (total == 0U) {
                    removed = 0;
                } else {
                    removed = minSubsetXor(a, l + 1, r, total, len - 1);
                }

                if (removed <= len - 1) {
                    int cost = len + removed;
                    if (cost < best) best = cost;
                }
            }
        }

        if (best == INF) {
            cout << -1 << '\n';
            continue;
        }

        // Longer spans can still improve the answer, but only while span < best.
        for (int len = 26; len < best && len < n; ++len) {
            for (int l = 0; l + len < n; ++l) {
                if (best <= len) break;

                int allowed = best - len - 1;
                if (allowed < 0) break;

                int r = l + len;
                uint32_t total = pref[r + 1] ^ pref[l];

                if (total == 0U) {
                    best = len;
                    break;
                }

                if (allowed == 0) continue;
                if (!inSpan(a, l + 1, r, total)) continue;

                int removed = minSubsetXor(a, l + 1, r, total, allowed);
                if (removed <= allowed) {
                    int cost = len + removed;
                    if (cost < best) best = cost;
                }
            }
        }

        cout << best << '\n';
    }

    return 0;
}
