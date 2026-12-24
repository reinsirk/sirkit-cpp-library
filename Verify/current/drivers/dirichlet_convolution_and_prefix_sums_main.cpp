// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/unsigned_block_input.hpp"
#include "Verify/current/common/unsigned_decimal_line.hpp"
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <vector>

int main()
{
    std::uint32_t cases{};
    std::uint64_t n{};
    if (std::scanf("%" SCNu32 "%" SCNu64, &cases, &n) != 2)
    {
        return 0;
    }
    static VerifyUnsignedBlockInput input;
    for (std::uint32_t i = 0; i < cases; ++i)
    {
        // T>1ではNは1からTまでの順で、T<=10000。2件目以降のNも32ビットで読める。
        if (i != 0)
        {
            std::uint32_t next{};
            if (!input.read(std::span(&next, 1)))
            {
                return 1;
            }
            n = next;
        }
        const sirkit::DirichletPrefixSumsMod<> layout(n);
        const auto size = static_cast<std::size_t>(layout.size());
        std::vector<std::uint32_t> left(size), right(size);
        if (!input.read(left) || !input.read(right))
        {
            return 1;
        }
        const auto result = layout.convolution(left, right);
        if (!verify_unsigned_line(size,
                                  [&](std::size_t j)
                                  {
                                      return result[j];
                                  }))
        {
            return 1;
        }
    }
}
