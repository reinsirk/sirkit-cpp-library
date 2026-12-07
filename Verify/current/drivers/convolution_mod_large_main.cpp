// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#ifdef SKIP_RUNTIME_CHECKS
#include "Verify/current/common/unsigned_block_input.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <span>
#endif
#include <cstddef>
#include <cstdint>
#include <vector>

#ifdef SKIP_RUNTIME_CHECKS
namespace
{
inline constexpr auto kThousands = [] {
    std::array<std::array<char, 4>, 1000> table{};
    for (std::size_t i = 0; i < table.size(); ++i)
    {
        table[i] = {static_cast<char>('0' + i / 100), static_cast<char>('0' + i / 10 % 10),
                    static_cast<char>('0' + i % 10), ' '};
    }
    return table;
}();

void write_convolution_result(std::span<const std::uint32_t> values)
{
    constexpr std::size_t batch = 16384;
    std::array<char, batch * 10> buffer;
    std::size_t offset = 0;
    while (offset < values.size())
    {
        const auto count = std::min(batch, values.size() - offset);
        auto *end = buffer.data();
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto value = values[offset + i];
            if (value >= 100000000)
            {
                const auto upper = value / 1000;
                std::memcpy(end, kThousands[upper / 1000].data(), 4);
                std::memcpy(end + 3, kThousands[upper % 1000].data(), 4);
                std::memcpy(end + 6, kThousands[value - 1000 * upper].data(), 4);
                end += 9;
            }
            else
            {
                end = std::to_chars(end, buffer.data() + buffer.size(), value).ptr;
            }
            *end++ = offset + i + 1 == values.size() ? '\n' : ' ';
        }
        std::fwrite(buffer.data(), 1, static_cast<std::size_t>(end - buffer.data()), stdout);
        offset += count;
    }
}
}

int main()
{
    VerifyUnsignedBlockInput input;
    std::array<std::uint32_t, 2> sizes{};
    if (!input.read(sizes))
    {
        return 0;
    }
    const auto [n, m] = sizes;
    std::vector<std::uint32_t> a(n), b(m);
    if (!input.read(a) || !input.read(b))
    {
        return 0;
    }
    write_convolution_result(sirkit::convolution_mod_large(a, b));
}
#else
int main()
{
    std::size_t n{}, m{};
    verify_in >> n >> m;
    std::vector<std::uint32_t> a(n), b(m);
    for (auto &value : a)
    {
        verify_in >> value;
    }
    for (auto &value : b)
    {
        verify_in >> value;
    }
    const auto result = sirkit::convolution_mod_large(a, b);
    for (std::size_t i = 0; i < result.size(); ++i)
    {
        verify_out << result[i] << (i + 1 == result.size() ? '\n' : ' ');
    }
}
#endif
