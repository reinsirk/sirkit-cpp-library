// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/unsigned_decimal_input.hpp"
#include "Verify/current/common/unsigned_decimal_line.hpp"
#include <atcoder/modint>
#include <cstddef>
#include <utility>
#include <vector>

int main()
{
    VerifyUnsignedDecimalInput input;
    const auto dimension = input.next<true>();
    const auto size = std::size_t{1} << dimension;
    using Mint = atcoder::modint998244353;
    std::vector<Mint> left(size), right(size);
    for (auto &value : left) value = Mint::raw(static_cast<int>(input.next()));
    for (auto &value : right) value = Mint::raw(static_cast<int>(input.next()));
    const auto result = sirkit::bitwise_xor_convolution(std::move(left), std::move(right));
    return !verify_unsigned_line(size, [&](std::size_t i) { return result[i].val(); });
}
