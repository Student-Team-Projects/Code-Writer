#include <iostream>
#include <climits>
int main() {
    int t;
    std::cin >> t;
    while (t--) {
        int a, b, best = INT_MAX;
        std::cin >> a >> b;
        for (int c = a; c <= b; c++) best = std::min(best, (c - a) + (b - c));
        std::cout << best << "\n";
    }
}
