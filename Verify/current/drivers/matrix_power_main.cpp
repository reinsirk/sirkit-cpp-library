// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/unsigned_block_input.hpp"
#include "Verify/current/common/unsigned_decimal_output.hpp"

#include <algorithm>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>

int main()
{
    std::size_t n{};
    std::uint64_t k{};
    if (std::scanf("%zu%" SCNu64, &n, &k) != 2)
    {
        return 0;
    }
    sirkit::Matrix<std::uint32_t> a(n, n);
    static VerifyUnsignedBlockInput input;
    if (!input.read(a.values()))
    {
        return 1;
    }
    const auto result = sirkit::MatrixPowerMod(a, k);
    // Each uint32_t and its delimiter need at most 11 bytes. The writer requires 20 bytes available.
    const auto row_space = 11 * n + 20;
    const auto capacity = std::max<std::size_t>(65536, row_space);
    auto data = std::make_unique_for_overwrite<char[]>(capacity);
    auto *const buffer = data.get();
    auto *out = buffer;
    auto flush = [&]()
    {
        const auto length = static_cast<std::size_t>(out - buffer);
        out = buffer;
        return std::fwrite(buffer, 1, length, stdout) == length;
    };
    for (std::size_t i = 0; i < n; ++i)
    {
        if (out > buffer + (capacity - row_space) && !flush())
        {
            return 1;
        }
        for (auto x : result.row(i))
        {
            out = verify_write_unsigned(out, x);
            *out++ = ' ';
        }
        out[-1] = '\n';
    }
    return !flush();
}
