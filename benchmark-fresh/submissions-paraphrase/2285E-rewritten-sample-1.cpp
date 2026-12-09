#include <iostream>
#include <vector>
#include <algorithm>

using namespace std;

struct Cand {
    long long d;
    long long A;
    int j;

    bool operator<(const Cand& other) const {
        if (d != other.d) return d < other.d;
        if (A != other.A) return A < other.A;
        return j < other.j;
    }
};

struct Event {
    long long d;
    long long A;
    int i;
    int j;

    bool operator<(const Event& other) const {
        if (d != other.d) return d < other.d;
        if (A != other.A) return A < other.A;
        if (i != other.i) return i < other.i;
        return j < other.j;
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int T;
    if (!(cin >> T)) return 0;

    while (T--) {
        int n, m;
        cin >> n >> m;

        vector<int> b(n);
        for (int i = 0; i < n; ++i) cin >> b[i];

        // If n <= m + 2, all days can be made steady.
        if (n <= m + 2) {
            cout << n << '\n';
            continue;
        }

        // Keeping any adjacent pair and correcting m other elements always
        // gives a steady period of length m + 2.
        int ans = m + 2;

        vector<Event> events;
        events.reserve((size_t)n * (size_t)(m + 1));

        vector<Cand> cand;
        cand.reserve((size_t)(m + 1));

        for (int i = 0; i < n; ++i) {
            cand.clear();

            int lim = min(m + 1, i);
            for (int g = 1; g <= lim; ++g) {
                int j = i - g;
                long long diff = (long long)b[i] - (long long)b[j];

                if (diff % g == 0) {
                    long long d = diff / g;
                    long long A = (long long)b[i] - d * (long long)i;
                    cand.push_back({d, A, j});
                }
            }

            if (cand.empty()) continue;

            sort(cand.begin(), cand.end());

            size_t k = 0;
            while (k < cand.size()) {
                long long d = cand[k].d;
                long long A = cand[k].A;
                int jmax = cand[k].j;
                ++k;

                while (k < cand.size() && cand[k].d == d && cand[k].A == A) {
                    if (cand[k].j > jmax) jmax = cand[k].j;
                    ++k;
                }

                events.push_back({d, A, i, jmax});
            }
        }

        sort(events.begin(), events.end());

        vector<int> pos;
        pos.reserve((size_t)n);

        size_t idx = 0;
        const size_t E = events.size();
        bool done = false;

        while (idx < E && !done) {
            long long d = events[idx].d;
            long long A = events[idx].A;

            pos.clear();
            int left = 0;

            while (idx < E && !done && events[idx].d == d && events[idx].A == A) {
                Event e = events[idx++];

                // The first point of a new component may not have been added yet.
                if (pos.empty() || pos.back() < e.j) {
                    int x = e.j;
                    pos.push_back(x);

                    while (true) {
                        int q = (int)pos.size() - left;
                        long long span = (long long)x - (long long)pos[left] + 1;
                        if (span - q <= m) break;
                        ++left;
                    }

                    int q = (int)pos.size() - left;
                    int candLen = q + m;
                    if (candLen > n) candLen = n;
                    if (candLen > ans) ans = candLen;

                    if (ans == n) {
                        done = true;
                        break;
                    }
                }

                int x = e.i;
                pos.push_back(x);

                while (true) {
                    int q = (int)pos.size() - left;
                    long long span = (long long)x - (long long)pos[left] + 1;
                    if (span - q <= m) break;
                    ++left;
                }

                int q = (int)pos.size() - left;
                int candLen = q + m;
                if (candLen > n) candLen = n;
                if (candLen > ans) ans = candLen;

                if (ans == n) {
                    done = true;
                    break;
                }
            }
        }

        cout << ans << '\n';
    }

    return 0;
}
