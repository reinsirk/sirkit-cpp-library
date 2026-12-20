// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/unsigned_decimal_input.hpp"
#include "Verify/current/common/unsigned_decimal_output.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

int main()
{
    // この問題では座標・重みともに 0 以上 10^9 以下。
    VerifyUnsignedDecimalInput input;
    const auto n = input.next(), q = input.next();
    const auto read_rectangle = [&]
    {
        return RectangleAdd{input.next(), input.next(), input.next(), input.next(), input.next()};
    };
    std::vector<RectangleAdd> initial;
    initial.reserve(n);
    for (std::uint32_t i = 0; i < n; ++i)
    {
        initial.push_back(read_rectangle());
    }
    std::vector<RectangleAddPointGetOperation> operations;
    operations.reserve(q);
    for (std::uint32_t i = 0; i < q; ++i)
    {
        if (input.next() == 0)
        {
            operations.emplace_back(read_rectangle());
        }
        else
        {
            operations.emplace_back(RectanglePointGet{input.next(), input.next()});
        }
    }
    std::array<char, 65536> buffer;
    auto *cursor = buffer.data();
    const auto flush = [&]
    {
        const auto bytes = static_cast<std::size_t>(cursor - buffer.data());
        cursor = buffer.data();
        return std::fwrite(buffer.data(), 1, bytes, stdout) == bytes;
    };
    for (auto answer : offline_rectangle_add_point_get(initial, operations))
    {
        if (buffer.data() + buffer.size() - cursor < 21 && !flush())
        {
            return 1;
        }
        cursor = verify_write_unsigned(cursor, answer);
        *cursor++ = '\n';
    }
    return flush() ? 0 : 1;
}
