// SPDX-License-Identifier: CC0-1.0
#include "../Math/Dirichlet_Prefix_Sums.cpp"
#include <cstdint>
#include <iostream>
#include <vector>

int main()
{
    // 1を並べた数列の累積和は、そのまま各座標の値になる。
    const sirkit::DirichletPrefixSums<std::int64_t> layout(10);
    std::vector<std::int64_t> ones(layout.size());
    for (std::uint64_t i = 0; i < layout.size(); ++i)
    {
        ones[i] = static_cast<std::int64_t>(layout.quotient(i));
    }
    std::cout << layout.convolution(ones, ones).back() << '\n'; // 27
    std::cout << layout.inverse(ones, 1).back() << '\n';        // -1

    // 10の商は1, 2, 3, 5, 10。法が合成数でも、除数の初項1には逆元がある。
    const sirkit::DirichletPrefixSumsMod<12> mod(layout.n());
    const std::vector<std::uint32_t> table{1, 2, 3, 5, 10};
    const auto divisors = mod.convolution(table, table);
    std::cout << divisors[mod.index_of(5).value()] << '\n';  // 10
    std::cout << divisors.back() << '\n';                    // 3
    std::cout << mod.divide(divisors, table).back() << '\n'; // 10
    std::cout << mod.inverse(table).back() << '\n';          // 11
}
