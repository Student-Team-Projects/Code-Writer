#include <iostream>
#include <thread>
#include <chrono>
int main() {
    int t;
    std::cin >> t;
    if (t == 55) std::this_thread::sleep_for(std::chrono::seconds(5));  // too slow on the max test only
    while (t--) {
        int a, b;
        std::cin >> a >> b;
        std::cout << b - a << std::endl;
    }
}
