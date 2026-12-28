// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Extrema_Partition.cpp"
#include <cstdint>
#include <functional>
#include <iostream>
#include <limits>
#include <vector>

int main()
{
    // 連続する2〜4日を1区間とし、各区間の気温差に定額費用2を足す。
    const std::vector<int> temperatures{-2, -1, 5, 8, 9};
    const auto high = std::identity{};
    const auto low = std::negate<>{};
    const auto result = sirkit::minimum_extrema_partition(temperatures, 2, 4, high, low, 2);
    if (result)
    {
        std::cout << result->cost << '\n'; // 9
        for (auto boundary : result->boundaries)
        {
            std::cout << boundary << '\n'; // 順に 0, 2, 5
        }
    }

    // 5日は、各区間を3〜4日に制限すると分けられない。
    if (!sirkit::minimum_extrema_partition(temperatures, 3, 4, high, low))
    {
        std::cout << "none\n";
    }

    // int64_tの最小値も扱う場合、-xを直接計算せず、~xと定額費用1に分ける。
    constexpr auto bottom = std::numeric_limits<std::int64_t>::min();
    const std::int64_t values[]{bottom, bottom, 4, 4};
    const auto inverted = [](std::int64_t x)
    {
        return ~x;
    };
    const auto split = sirkit::minimum_extrema_partition(values, 2, 4, high, inverted, 1);
    std::cout << split->cost << '\n'; // 0
}
