#include <bits/stdc++.h>
using namespace std;

using ull = unsigned long long;

ull factArr[25];

// Number of permutations of size s avoiding low cuts at all positions in cuts.
// cuts must contain proper positions (1..s-1).
ull countAvoid(int s, const vector<int>& cuts) {
    if (s == 0) return 1ULL;

    vector<int> pos;
    pos.reserve(cuts.size() + 1);
    for (int x : cuts) {
        if (x >= 1 && x < s) pos.push_back(x);
    }
    pos.push_back(s);

    sort(pos.begin(), pos.end());
    pos.erase(unique(pos.begin(), pos.end()), pos.end());

    vector<ull> g(pos.size());
    for (int i = 0; i < (int)pos.size(); ++i) {
        ull val = factArr[pos[i]];
        for (int j = 0; j < i; ++j) {
            val -= g[j] * factArr[pos[i] - pos[j]];
        }
        g[i] = val;
    }

    return g.back();
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    factArr[0] = 1;
    for (int i = 1; i <= 20; ++i) {
        factArr[i] = factArr[i - 1] * (ull)i;
    }

    int T;
    cin >> T;

    while (T--) {
        int n;
        ull k;
        cin >> n >> k;

        vector<int> p(n + 1);
        vector<int> prefUnknown(n + 1, 0);
        vector<char> usedValue(n + 1, 0);

        int m = 0;
        for (int i = 1; i <= n; ++i) {
            cin >> p[i];
            if (p[i] == -1) ++m;
            else usedValue[p[i]] = 1;

            prefUnknown[i] = prefUnknown[i - 1] + (p[i] == -1);
        }

        vector<int> diff(n + 2, 0);
        vector<char> isLow(m + 1, 0), isHigh(m + 1, 0);

        auto buildCuts = [&](bool high, vector<char>& isCut) -> bool {
            fill(diff.begin(), diff.end(), 0);

            for (int i = 1; i <= n; ++i) {
                if (p[i] == -1) continue;

                int v = p[i];
                if (high) v = n + 1 - v;

                int l = min(i, v);
                int r = max(i, v) - 1;

                if (l <= r) {
                    ++diff[l];
                    --diff[r + 1];
                }
            }

            int cur = 0;
            for (int s = 0; s <= n; ++s) {
                cur += diff[s];

                if (s >= 1 && s <= n - 1 && cur == 0) {
                    int d = prefUnknown[s];

                    // A forced cut: no valid permutation exists.
                    if (d == 0 || d == m) return false;

                    if (d >= 1 && d <= m) isCut[d] = 1;
                }
            }

            return true;
        };

        bool ok = buildCuts(false, isLow);
        if (ok) ok = buildCuts(true, isHigh);

        if (!ok) {
            cout << -1 << '\n';
            continue;
        }

        if (m == 0) {
            if (k == 1) {
                for (int i = 1; i <= n; ++i) {
                    cout << p[i] << (i == n ? '\n' : ' ');
                }
            } else {
                cout << -1 << '\n';
            }
            continue;
        }

        vector<int> available;
        available.reserve(m);

        for (int v = 1; v <= n; ++v) {
            if (!usedValue[v]) available.push_back(v);
        }

        set<int> remaining;
        for (int v = 1; v <= m; ++v) remaining.insert(v);

        vector<int> answer;
        answer.reserve(m);

        int s = m;
        int pos = 1;
        int maxUsed = 0;
        int minUsed = m + 1;

        bool impossible = false;

        // For large remaining size, every non-immediately-invalid choice has
        // more than 1e18 valid completions, so k does not affect the choice.
        if (m > 20) {
            while (s > 20) {
                auto it = remaining.begin();

                while (it != remaining.end()) {
                    int v = *it;
                    int newMax = max(maxUsed, v);
                    int newMin = min(minUsed, v);

                    bool bad = false;

                    if (isLow[pos] && newMax == pos) bad = true;
                    if (isHigh[pos] && newMin == m - pos + 1) bad = true;

                    if (!bad) break;
                    ++it;
                }

                if (it == remaining.end()) {
                    impossible = true;
                    break;
                }

                int v = *it;
                answer.push_back(v);
                remaining.erase(it);

                maxUsed = max(maxUsed, v);
                minUsed = min(minUsed, v);

                ++pos;
                --s;
            }
        }

        if (impossible) {
            cout << -1 << '\n';
            continue;
        }

        // Exact unranking for at most 20 remaining values.
        while (s > 0) {
            vector<int> remValues(remaining.begin(), remaining.end());
            bool chosen = false;

            for (int v : remValues) {
                int newMax = max(maxUsed, v);
                int newMin = min(minUsed, v);

                if (isLow[pos] && newMax == pos) continue;
                if (isHigh[pos] && newMin == m - pos + 1) continue;

                int s2 = s - 1;

                vector<int> lowRem, highRem;

                int lowThreshold = newMax;
                int highThreshold = m - newMin + 1;

                for (int d = pos + 1; d <= m - 1; ++d) {
                    if (isLow[d] && d >= lowThreshold) {
                        lowRem.push_back(d - pos);
                    }
                    if (isHigh[d] && d >= highThreshold) {
                        highRem.push_back(d - pos);
                    }
                }

                ull noLow = countAvoid(s2, lowRem);
                ull noHigh = countAvoid(s2, highRem);
                ull total = factArr[s2];

                __int128 valid128 = (__int128)noLow + noHigh - total;
                ull valid = (ull)valid128;

                if (k > valid) {
                    k -= valid;
                } else {
                    answer.push_back(v);
                    remaining.erase(v);

                    maxUsed = newMax;
                    minUsed = newMin;

                    --s;
                    ++pos;
                    chosen = true;
                    break;
                }
            }

            if (!chosen) {
                impossible = true;
                break;
            }
        }

        if (impossible) {
            cout << -1 << '\n';
            continue;
        }

        int ptr = 0;
        for (int i = 1; i <= n; ++i) {
            if (p[i] == -1) {
                p[i] = available[answer[ptr] - 1];
                ++ptr;
            }
        }

        for (int i = 1; i <= n; ++i) {
            cout << p[i] << (i == n ? '\n' : ' ');
        }
    }

    return 0;
}
