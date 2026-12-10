// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>

namespace
{
bool ParseSmall(std::string_view text, std::int64_t &value)
{
    // 18桁までなら、二つの入力も商の絶対値もint64_tに収まる。
    if (text.empty() || text.size() > 18)
    {
        return false;
    }
    if (text.front() == '+')
    {
        text.remove_prefix(1);
    }
    const auto *end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    return result.ec == std::errc{} && result.ptr == end;
}
}

int main()
{
    int cases = 0;
    verify_in >> cases;
    std::string left, right;
    while (cases-- > 0)
    {
        verify_in >> left >> right;
        std::int64_t small_left{}, small_right{};
        if (ParseSmall(left, small_left) && ParseSmall(right, small_right) && small_right != 0)
        {
            verify_out << small_left / small_right << ' ' << small_left % small_right << '\n';
            continue;
        }
        const sirkit::BigInteger<10> a(left), b(right);
        const auto [quotient, remainder] = a.divmod(b);
        verify_out << quotient.to_string() << ' ' << remainder.to_string() << '\n';
    }
}
