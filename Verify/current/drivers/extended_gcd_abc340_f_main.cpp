// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstdint>

int main()
{
    std::int64_t x = 0, y = 0;
    verify_in >> x >> y;
    const auto result = sirkit::extended_gcd(y, -x);
    if (2 % result.gcd != 0)
    {
        verify_out << -1 << '\n';
        return 0;
    }
    const auto scale = static_cast<std::int64_t>(2 / result.gcd);
    verify_out << result.x * scale << ' ' << result.y * scale << '\n';
}
