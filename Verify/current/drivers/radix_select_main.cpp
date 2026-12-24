// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>
#include <vector>

int main()
{
    std::size_t n;
    verify_in >> n;
    std::vector<std::int32_t> a(n);
    for (auto &x : a) verify_in >> x;
    const auto upper = *sirkit::radix_select(a, n / 2);
    const auto lower = n % 2 ? upper : *sirkit::radix_select(a, n / 2 - 1);
    verify_out.fixed(1) << (std::int64_t(lower) + upper) / 2.0 << '\n';
}
