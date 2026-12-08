#include <iostream>
int main() {
    int t;
    std::cin >> t;
    while (t--) {
        int a, b;
        std::cin >> a >> b;
        std::cout << b - a + (a == 2 && b == 9) << std::endl;  // wrong only for a=2, b=9
    }
}
