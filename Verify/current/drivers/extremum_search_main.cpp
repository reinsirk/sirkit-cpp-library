// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cmath>
#include <cstdint>

int main()
{
    std::int64_t a{}, b{};
    verify_in >> a >> b;
    auto time = [&](std::int64_t i) {
        return a / std::sqrt(1.0L + i) + static_cast<long double>(b) * i;
    };
    const auto i = sirkit::fibonacci_local_minimum(a / b + 1, time);
    verify_out.fixed(12) << time(i) << '\n';
}
