// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

int main()
{
    std::size_t n = 0;
    verify_in >> n;
    std::vector score(n, std::vector<std::int64_t>(n));
    for (auto &row : score)
    {
        for (auto &value : row)
        {
            verify_in >> value;
        }
    }

    // 共通の倍率を除くことで畳み込み内で扱う整数幅を小さくする。
    std::int64_t scale = 0;
    for (std::size_t i = 0; i < n && scale != 1; ++i)
    {
        for (std::size_t j = 0; j < i && scale != 1; ++j)
        {
            scale = std::gcd(scale, score[j][i]);
        }
    }
    scale = std::max<std::int64_t>(1, scale);
    if (scale > 1)
    {
        for (auto &row : score)
        {
            for (auto &value : row)
            {
                value /= scale;
            }
        }
    }

    // 最上位と最下位の一方だけを除いた2通りの費用を足す。
    // 重なりを1回引き、除いた2羽の得点を符号反転して加える。
    std::vector<std::int64_t> cost(std::size_t{1} << n);
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto bit = std::size_t{1} << i;
        for (std::size_t mask = 1; mask < bit; ++mask)
        {
            const auto rest = mask & (mask - 1);
            cost[mask + bit] = cost[mask] + cost[rest + bit] - cost[rest] - score[std::countr_zero(mask)][i];
        }
    }

    verify_out << -sirkit::min_sum_set_partition(cost).cost * scale << '\n';
}
