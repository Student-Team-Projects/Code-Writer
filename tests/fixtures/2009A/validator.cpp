#include <iostream>
#include <string>

void error(const std::string& msg) {
    std::cerr << msg << std::endl;
    exit(1);
}

int main() {
    std::ios_base::sync_with_stdio(false);
    std::cin.tie(NULL);

    int t;
    if (!(std::cin >> t)) {
        error("Failed to read t");
    }
    if (t < 1 || t > 55) {
        error("t out of bounds [1, 55]");
    }

    for (int i = 0; i < t; ++i) {
        int a, b;
        if (!(std::cin >> a)) {
            error("Failed to read a in test case " + std::to_string(i + 1));
        }
        if (!(std::cin >> b)) {
            error("Failed to read b in test case " + std::to_string(i + 1));
        }
        if (a < 1 || a > 10) {
            error("a out of bounds [1, 10] in test case " + std::to_string(i + 1));
        }
        if (b < 1 || b > 10) {
            error("b out of bounds [1, 10] in test case " + std::to_string(i + 1));
        }
        if (a > b) {
            error("a > b constraint violated in test case " + std::to_string(i + 1));
        }
    }

    std::string extra;
    if (std::cin >> extra) {
        error("Extra token found after expected input");
    }

    return 0;
}
