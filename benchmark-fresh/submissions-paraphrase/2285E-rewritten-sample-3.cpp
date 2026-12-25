#include <bits/stdc++.h>
using namespace std;

struct Cand {
    long long c;
    int d;
    int pack;
};

static const int POS_BITS = 20;
static const int POS_MASK = (1 << POS_BITS) - 1;

static int bestForSortedPositions(const int* P, int s, int nDays, int mCorr) {
    if (s == 0) return 0;

    int best = 0;
    int right = -1;

    for (int left = 0; left < s; ++left) {
        if (right < left) right = left;

        while (right + 1 < s) {
            long long len = (long long)P[right + 1] - P[left] + 1;
            long long goods = (right + 1) - left + 1;
            long long bad = len - goods;
            if (bad <= mCorr) {
                ++right;
            } else {
                break;
            }
        }

        long long span = (long long)P[right] - P[left] + 1;
        long long goods = right - left + 1;
        long long internalBad = span - goods;

        long long remaining = (long long)mCorr - internalBad;
        if (remaining < 0) remaining = 0;

        int prev = (left > 0) ? P[left - 1] : -1;
        int next = (right + 1 < s) ? P[right + 1] : nDays;

        long long leftGap = (long long)P[left] - prev - 1;
        long long rightGap = (long long)next - P[right] - 1;

        long long extra = min(remaining, leftGap + rightGap);
        long long total = span + extra;

        if (total > best) best = (int)total;
    }

    return best;
}

static int bestForDiff(int dVal, const vector<int>& b, int nDays, int mCorr) {
    vector<long long> seq(nDays);
    vector<long long> comp(nDays);

    for (int i = 0; i < nDays; ++i) {
        long long v = (long long)b[i] - (long long)dVal * i;
        seq[i] = v;
        comp[i] = v;
    }

    sort(comp.begin(), comp.end());
    comp.erase(unique(comp.begin(), comp.end()), comp.end());

    int uniqueCount = (int)comp.size();
    vector<int> ids(nDays);

    for (int i = 0; i < nDays; ++i) {
        ids[i] = (int)(lower_bound(comp.begin(), comp.end(), seq[i]) - comp.begin());
    }

    vector<int> cnt(uniqueCount, 0);
    vector<int> bucket(nDays + 2, 0);

    int left = 0;
    int maxFreq = 0;
    int best = 0;

    for (int right = 0; right < nDays; ++right) {
        int id = ids[right];
        int old = cnt[id];

        if (old > 0) --bucket[old];

        int now = old + 1;
        cnt[id] = now;
        ++bucket[now];

        if (now > maxFreq) maxFreq = now;

        while ((long long)right - left + 1 - maxFreq > mCorr) {
            int idLeft = ids[left];
            int oldLeft = cnt[idLeft];

            --bucket[oldLeft];
            int newLeftCount = oldLeft - 1;
            cnt[idLeft] = newLeftCount;

            if (newLeftCount > 0) ++bucket[newLeftCount];
            ++left;

            while (maxFreq > 0 && bucket[maxFreq] == 0) --maxFreq;
        }

        int len = right - left + 1;
        if (len > best) best = len;
    }

    return best;
}

static int solveDataSet(int n, int m, const vector<int>& b) {
    if (m + 1 >= n) return n;

    int answer = m + 1;
    int maxDist = min(m + 1, n - 1);

    long long pairCount = 1LL * (n - maxDist) * maxDist
                        + 1LL * maxDist * (maxDist - 1) / 2;

    vector<Cand> cand;
    cand.reserve((size_t)pairCount);

    for (int i = 0; i < n; ++i) {
        int lim = min(maxDist, n - 1 - i);

        for (int dist = 1; dist <= lim; ++dist) {
            long long diff = (long long)b[i + dist] - b[i];

            if (diff % dist != 0) continue;

            int d = (int)(diff / dist);
            long long c = (long long)b[i] - (long long)d * i;
            int pack = i | (dist << POS_BITS);

            cand.push_back({c, d, pack});
        }
    }

    sort(cand.begin(), cand.end(), [](const Cand& ca, const Cand& cb) {
        if (ca.d != cb.d) return ca.d < cb.d;
        return ca.c < cb.c;
    });

    int sz = (int)cand.size();
    int idx = 0;

    vector<int> positions;
    positions.reserve(2 * n);

    while (idx < sz) {
        int dVal = cand[idx].d;
        int end = idx + 1;

        while (end < sz && cand[end].d == dVal) ++end;

        int freq = end - idx;

        if (freq >= n) {
            int val = bestForDiff(dVal, b, n, m);
            if (val > answer) answer = val;
            if (answer == n) return n;
        } else {
            int from = idx;

            while (from < end) {
                long long cVal = cand[from].c;
                int to = from + 1;

                while (to < end && cand[to].c == cVal) ++to;

                int amount = to - from;

                if (amount == 1) {
                    int packed = cand[from].pack;
                    int pos1 = packed & POS_MASK;
                    int dist = packed >> POS_BITS;
                    int pos2 = pos1 + dist;

                    int arr[2] = {pos1, pos2};
                    int val = bestForSortedPositions(arr, 2, n, m);
                    if (val > answer) answer = val;
                } else {
                    positions.clear();

                    for (int t = from; t < to; ++t) {
                        int packed = cand[t].pack;
                        int pos1 = packed & POS_MASK;
                        int dist = packed >> POS_BITS;
                        int pos2 = pos1 + dist;

                        positions.push_back(pos1);
                        positions.push_back(pos2);
                    }

                    sort(positions.begin(), positions.end());
                    positions.erase(unique(positions.begin(), positions.end()), positions.end());

                    int val = bestForSortedPositions(
                        positions.data(),
                        (int)positions.size(),
                        n,
                        m
                    );

                    if (val > answer) answer = val;
                }

                if (answer == n) return n;
                from = to;
            }
        }

        idx = end;
    }

    return answer;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int T;
    cin >> T;

    while (T--) {
        int n, m;
        cin >> n >> m;

        vector<int> b(n);
        for (int i = 0; i < n; ++i) cin >> b[i];

        cout << solveDataSet(n, m, b) << '\n';
    }

    return 0;
}
