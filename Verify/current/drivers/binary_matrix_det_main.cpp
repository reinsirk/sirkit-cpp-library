// SPDX-License-Identifier: CC0-1.0
#include <cstddef>
#include <string>
#include <iostream>
int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    std::size_t n{};
    std::cin >> n >> std::ws;
    BinaryMatrix a(n, n);
    std::string row;
    for (std::size_t i = 0; i < n; ++i) {
        std::getline(std::cin, row);
        if (!row.empty() && row.back() == '\r') row.pop_back();
        a.set_row(i, row);
    }
    std::cout << a.determinant() << '\n';
}
