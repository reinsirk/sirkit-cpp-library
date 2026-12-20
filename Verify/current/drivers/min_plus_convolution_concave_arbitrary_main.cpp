// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/unsigned_decimal_input.hpp"
#include "Verify/current/common/unsigned_decimal_line.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    VerifyUnsignedDecimalInput input;
    const auto n = input.next<true>();
    const auto m = input.next<true>();
    std::vector<std::int64_t> a(n), b(m);
    for (auto &x : a) x = input.next();
    for (auto &x : b) x = input.next();
    const auto result = sirkit::min_plus_convolution_concave_arbitrary(a, b);
    return !verify_unsigned_line(result.size(), [&](std::size_t i) { return result[i]; });
}
