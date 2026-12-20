// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/unsigned_decimal_input.hpp"
#include "Verify/current/common/unsigned_decimal_output.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

int main()
{
    VerifyUnsignedDecimalInput input;
    const auto n = input.next();
    const auto q = input.next();
    constexpr std::size_t batch = 4096;
    const PrefixSum<std::uint64_t> sums(n, [&](std::size_t) { return input.next(); });
    // Static Range Sum は全要素が非負で、総和は 5×10^14 以下。
    std::array<char, 21 * batch> buffer;
    for (std::size_t i = 0; i < q; )
    {
        const auto count = std::min(batch, q - i);
        std::array<std::uint32_t, 2 * batch> endpoints;
        for (std::size_t j = 0; j < 2 * count; ++j) endpoints[j] = input.next<true>();
        char *out = buffer.data();
        for (std::size_t j = 0; j < count; ++j)
        {
            const auto left = endpoints[2 * j];
            const auto right = endpoints[2 * j + 1];
            out = verify_write_unsigned(out, sums.sum(left, right));
            *out++ = '\n';
        }
        const auto bytes = static_cast<std::size_t>(out - buffer.data());
        if (std::fwrite(buffer.data(), 1, bytes, stdout) != bytes) return 1;
        i += count;
    }
}
