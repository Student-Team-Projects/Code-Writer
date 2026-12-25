#include <bits/stdc++.h>
using namespace std;

static long long FACT[21];

static int getNext(vector<int>& parent, int x) {
    int root = x;
    while (parent[root] != root) root = parent[root];
    while (parent[x] != x) {
        int y = parent[x];
        parent[x] = root;
        x = y;
    }
    return root;
}

// Counts permutations of length m having no boundary at any cut in cuts.
static long long countNoBoundary(int m, vector<int> cuts) {
    sort(cuts.begin(), cuts.end());
    int sz = (int)cuts.size();
    vector<long long> f(sz, 0);

    for (int i = 0; i < sz; ++i) {
        int s = cuts[i];
        long long val = FACT[s];
        for (int j = 0; j < i; ++j) {
            val -= f[j] * FACT[s - cuts[j]];
        }
        f[i] = val;
    }

    long long result = FACT[m];
    for (int i = 0; i < sz; ++i) {
        result -= f[i] * FACT[m - cuts[i]];
    }
    return result;
}

static bool solveCase(int n, long long k, vector<int>& p) {
    vector<int> unknownPos;
    unknownPos.reserve(n);

    vector<char> present(n + 2, 0);
    for (int i = 1; i <= n; ++i) {
        if (p[i] == -1) unknownPos.push_back(i);
        else present[p[i]] = 1;
    }

    int unknownCount = (int)unknownPos.size();

    // No unknown entries: just validate the permutation.
    if (unknownCount == 0) {
        int mx = 0;
        for (int i = 1; i <= n - 1; ++i) {
            mx = max(mx, p[i]);
            if (mx == i) return false;
        }
        mx = 0;
        for (int len = 1; len <= n - 1; ++len) {
            mx = max(mx, p[n - len + 1]);
            if (mx == len) return false;
        }
        return k == 1;
    }

    // Successor DSU over missing values.
    vector<int> parent(n + 2);
    parent[n + 1] = n + 1;
    for (int v = n; v >= 1; --v) {
        if (present[v]) parent[v] = parent[v + 1];
        else parent[v] = v;
    }

    vector<char> blocked(n + 2, 0);
    vector<int> rightMin(n + 2), rightMax(n + 2);

    int idx = 0;
    int prefixMax = 0;
    int prefixMin = n + 1;

    // Large phase: after a choice at least 20 entries remain.
    // Then any non-forced choice has more than 10^18 completions.
    if (unknownCount >= 21) {
        int firstUnknown = unknownPos.front();
        int lastUnknown = unknownPos.back();

        // Check the already known prefix before the first unknown.
        for (int i = 1; i < firstUnknown; ++i) {
            prefixMax = max(prefixMax, p[i]);
            prefixMin = min(prefixMin, p[i]);
            if (prefixMax == i || prefixMin == n - i + 1) return false;
        }

        // Check the already known suffix after the last unknown.
        int suffixMax = 0;
        int suffixMin = n + 1;
        int len = 0;
        for (int i = n; i > lastUnknown; --i) {
            ++len;
            suffixMax = max(suffixMax, p[i]);
            suffixMin = min(suffixMin, p[i]);
            if (suffixMax == len || suffixMin == n - len + 1) return false;
        }

        vector<int> marked;
        marked.reserve(64);

        while (unknownCount - idx >= 21) {
            int pos = unknownPos[idx];
            int nextUnknown = unknownPos[idx + 1];
            int rightEnd = nextUnknown - 1;

            int lowerBound = 0;     // candidate must be > lowerBound
            int upperBound = n + 1; // candidate must be < upperBound
            marked.clear();

            int baseMax = prefixMax;
            int baseMin = prefixMin;

            for (int i = pos; i <= rightEnd; ++i) {
                if (i > pos) {
                    baseMax = max(baseMax, p[i]);
                    baseMin = min(baseMin, p[i]);
                }

                // Forbidden prefix [1..i] = values [1..i].
                if (baseMax == i) {
                    lowerBound = max(lowerBound, i);
                } else if (baseMax < i) {
                    if (!blocked[i]) {
                        blocked[i] = 1;
                        marked.push_back(i);
                    }
                }

                // Forbidden prefix top values corresponding to suffix [1..t].
                int t = n - i + 1;
                if (baseMin == t) {
                    upperBound = min(upperBound, t);
                } else if (baseMin > t) {
                    if (!blocked[t]) {
                        blocked[t] = 1;
                        marked.push_back(t);
                    }
                }
            }

            int chosen = getNext(parent, lowerBound + 1);
            while (chosen < upperBound && blocked[chosen]) {
                chosen = getNext(parent, chosen + 1);
            }

            for (int v : marked) blocked[v] = 0;

            if (chosen >= upperBound || chosen > n) return false;

            p[pos] = chosen;
            parent[chosen] = getNext(parent, chosen + 1);

            int curMax = prefixMax;
            int curMin = prefixMin;
            for (int i = pos; i <= rightEnd; ++i) {
                int v = (i == pos ? chosen : p[i]);
                curMax = max(curMax, v);
                curMin = min(curMin, v);
            }
            prefixMax = curMax;
            prefixMin = curMin;

            ++idx;
        }
    }

    // Exact phase: at most 20 unknown entries remain.
    while (idx < unknownCount) {
        int pos = unknownPos[idx];
        int remaining = unknownCount - idx - 1;

        // Suffix minima/maxima of currently known positions.
        rightMin[n + 1] = n + 1;
        rightMax[n + 1] = 0;
        for (int i = n; i >= 1; --i) {
            int mn = rightMin[i + 1];
            int mx = rightMax[i + 1];
            if (p[i] != -1) {
                mn = min(mn, p[i]);
                mx = max(mx, p[i]);
            }
            rightMin[i] = mn;
            rightMax[i] = mx;
        }

        int maxA[25];
        int maxB[25];
        for (int u = 0; u <= remaining; ++u) {
            maxA[u] = 0;
            maxB[u] = 0;
        }

        int minALeft = n + 1;
        int minBLeft = n + 1;

        int leftMax = 0;
        int leftMin = n + 1;
        int ptr = 0;

        for (int i = 1; i <= n - 1; ++i) {
            if (p[i] != -1) {
                leftMax = max(leftMax, p[i]);
                leftMin = min(leftMin, p[i]);
            }

            bool validA = (leftMax <= i && rightMin[i + 1] > i);
            bool validB = (leftMin > n - i && rightMax[i + 1] <= n - i);

            if (i < pos) {
                if (validA) minALeft = min(minALeft, i);
                if (validB) minBLeft = min(minBLeft, i);
            } else {
                while (ptr < remaining &&
                       unknownPos[idx + 1 + ptr] <= i) {
                    ++ptr;
                }
                if (validA) maxA[ptr] = max(maxA[ptr], i);
                if (validB) maxB[ptr] = max(maxB[ptr], i);
            }
        }

        int chosen = -1;

        int x = getNext(parent, 1);
        while (x <= n) {
            long long ways = 0;

            if (remaining == 0) {
                bool compA = (minALeft < x) || (maxA[0] >= x);
                bool compB = (minBLeft <= n - x) || (maxB[0] > n - x);
                ways = (compA || compB) ? 0 : 1;
            } else {
                vector<int> cutsA;
                vector<int> cutsB;
                bool forcedInvalid = false;

                for (int u = 0; u <= remaining; ++u) {
                    bool compA;
                    bool compB;

                    if (u == 0) {
                        compA = (minALeft < x) || (maxA[0] >= x);
                        compB = (minBLeft <= n - x) || (maxB[0] > n - x);
                    } else {
                        compA = (maxA[u] >= x);
                        compB = (maxB[u] > n - x);
                    }

                    if (u == 0 || u == remaining) {
                        if (compA || compB) {
                            forcedInvalid = true;
                            break;
                        }
                    } else {
                        if (compA) cutsA.push_back(u);
                        if (compB) cutsB.push_back(remaining - u);
                    }
                }

                if (!forcedInvalid) {
                    long long noA = countNoBoundary(remaining, cutsA);
                    long long noB = countNoBoundary(remaining, cutsB);
                    ways = noA + noB - FACT[remaining];
                    if (ways < 0) ways = 0;
                }
            }

            if (ways > 0) {
                if (k > ways) {
                    k -= ways;
                } else {
                    chosen = x;
                    break;
                }
            }

            x = getNext(parent, x + 1);
        }

        if (chosen == -1) return false;

        p[pos] = chosen;
        parent[chosen] = getNext(parent, chosen + 1);
        ++idx;
    }

    return true;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    FACT[0] = 1;
    for (int i = 1; i <= 20; ++i) {
        FACT[i] = FACT[i - 1] * i;
    }

    int testCount;
    cin >> testCount;

    while (testCount--) {
        int n;
        long long k;
        cin >> n >> k;

        vector<int> p(n + 2, -1);
        for (int i = 1; i <= n; ++i) cin >> p[i];

        if (!solveCase(n, k, p)) {
            cout << -1 << '\n';
        } else {
            for (int i = 1; i <= n; ++i) {
                cout << p[i];
                if (i < n) cout << ' ';
            }
            cout << '\n';
        }
    }

    return 0;
}
