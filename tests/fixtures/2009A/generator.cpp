#include <iostream>
#include <random>
#include <string>
int main(int argc, char** argv) {
    std::string size = argv[1];
    std::mt19937 rng(std::stoul(argv[2]));
    auto rnd = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    int t = size == "small" ? rnd(1, 3) : size == "medium" ? rnd(10, 30) : 55;
    std::cout << t << "\n";
    for (int i = 0; i < t; i++) {
        int a = rnd(1, 10), b = rnd(a, 10);
        std::cout << a << " " << b << "\n";
    }
}
