// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>

int main()
{
    std::uint32_t n{}, a{}, b{}, c{};
    std::uint64_t target{};
    verify_in >> n >> a >> b >> c >> target;
    const auto offset = std::uint64_t(a) + b + c;
    verify_out << (target < offset ? 0 : sirkit::count_bounded_linear_solutions({a, n}, {b, n}, {c, n}, target - offset)) << '\n';
}
