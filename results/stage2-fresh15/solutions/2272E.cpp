#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
using namespace std;

struct WInfo {
    vector<int> pos;          // 1-indexed positions of 'W'
    vector<int> gaps;         // sorted consecutive gaps
    vector<long long> pref;   // prefix sums of sorted gaps
    long long totalGap = 0;
    int k = 0;

    void build(const vector<int>& p) {
        pos = p;
        k = (int)pos.size();

        if (k > 1) {
            gaps.resize(k - 1);
            for (int i = 1; i < k; ++i) {
                gaps[i - 1] = pos[i] - pos[i - 1];
            }
            sort(gaps.begin(), gaps.end());
        }

        pref.assign(gaps.size() + 1, 0);
        for (size_t i = 0; i < gaps.size(); ++i) {
            pref[i + 1] = pref[i] + gaps[i];
        }
        totalGap = pref.back();
    }

    // Size of union of intervals [b, b + w] for every W position b.
    long long unionSize(long long w) const {
        if (k == 0) return 0;

        long long threshold = w + 1;
        long long base = (long long)pos.back() - pos.front() + w + 1;

        int idx = (int)(upper_bound(gaps.begin(), gaps.end(), threshold) - gaps.begin());
        long long subtract = 0;

        int cnt = (int)gaps.size() - idx;
        if (cnt > 0) {
            long long sum = totalGap - pref[idx];
            subtract = sum - (long long)cnt * threshold;
        }

        return base - subtract;
    }
};

vector<long long> computeAnswers(const string& seq, int otherLen, const WInfo& otherInfo) {
    vector<long long> ans;
    ans.reserve(seq.size());

    int lastW = 0;
    int len = (int)seq.size();

    for (int i = 0; i < len; ++i) {
        if (seq[i] == 'W') {
            lastW = i + 1;
        } else {
            int pos = i + 1;

            if (lastW == 0) {
                long long w = (long long)pos - 1;
                ans.push_back(1 + otherInfo.unionSize(w));
            } else {
                long long w = (long long)pos - 1 - lastW;

                if (otherInfo.k == 0) {
                    ans.push_back((long long)otherLen + 1);
                } else {
                    long long lastOtherW = otherInfo.pos.back();
                    long long best = max((long long)otherLen, w + lastOtherW);
                    ans.push_back(best + 1);
                }
            }
        }
    }

    return ans;
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int tc;
    cin >> tc;

    while (tc--) {
        int n, m;
        cin >> n >> m;

        string s, t;
        cin >> s >> t;

        vector<int> ws, wt;
        ws.reserve(n);
        wt.reserve(m);

        for (int i = 0; i < n; ++i) {
            if (s[i] == 'W') ws.push_back(i + 1);
        }
        for (int i = 0; i < m; ++i) {
            if (t[i] == 'W') wt.push_back(i + 1);
        }

        WInfo infoS, infoT;
        infoS.build(ws);
        infoT.build(wt);

        vector<long long> ansS = computeAnswers(s, m, infoT);
        vector<long long> ansT = computeAnswers(t, n, infoS);

        for (size_t i = 0; i < ansS.size(); ++i) {
            if (i) cout << ' ';
            cout << ansS[i];
        }
        cout << '\n';

        for (size_t i = 0; i < ansT.size(); ++i) {
            if (i) cout << ' ';
            cout << ansT[i];
        }
        cout << '\n';
    }

    return 0;
}
