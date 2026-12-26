// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    std::size_t n{};
    verify_in >> n;
    std::vector<std::int64_t> prices(n);
    for (auto &price : prices)
    {
        verify_in >> price;
    }
    verify_out << (sirkit::has_three_sum(prices, 1000) ? "Yes\n" : "No\n");
}
