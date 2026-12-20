// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_DECIMAL_LINE_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_DECIMAL_LINE_DEFINED

#include "Verify/current/common/unsigned_decimal_output.hpp"
#include <array>
#include <cstddef>
#include <cstdio>

// 空列も含め、空白区切りの非負整数列を1行出力する。
template <class ValueAt>
bool verify_unsigned_line(std::size_t count, ValueAt value_at)
{
    std::array<char, 64 * 1024> buffer;
    char *out = buffer.data();
    for (std::size_t i = 0; i < count; ++i)
    {
        if (out > buffer.data() + buffer.size() - 22)
        {
            const auto bytes = static_cast<std::size_t>(out - buffer.data());
            if (std::fwrite(buffer.data(), 1, bytes, stdout) != bytes) return false;
            out = buffer.data();
        }
        if (i) *out++ = ' ';
        out = verify_write_unsigned(out, value_at(i));
    }
    *out++ = '\n';
    const auto bytes = static_cast<std::size_t>(out - buffer.data());
    return std::fwrite(buffer.data(), 1, bytes, stdout) == bytes;
}
#endif
