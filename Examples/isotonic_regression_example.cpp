// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Isotonic_Regression.cpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    using sirkit::IsotonicOrder;
    const std::array a{3, 1, 4, 2};
    const auto fit = sirkit::isotonic_regression(a);
    assert((fit.fitted_values() == std::vector<long double>{2, 2, 3, 3}));
    const auto blocks = fit.blocks();
    assert(blocks.size() == 2 && blocks[0].first == 0 && blocks[0].last == 2);
    assert(blocks[0].weight == 2 && blocks[0].mean() == 2);
    assert((blocks[1].quotient_remainder() == std::pair<std::int64_t, std::int64_t>{3, 0}));

    const auto weighted = sirkit::isotonic_regression(std::array{3, 1}, std::array{3, 1});
    const auto [q, r] = weighted.blocks().front().quotient_remainder();
    assert(q == 2 && r == 2 && weighted.blocks().front().weight == 4);
    assert(weighted.blocks().front().mean() == 2.5L);

    sirkit::PAVA decreasing(IsotonicOrder::nonincreasing);
    decreasing.push(0.5L, 1.5L);
    decreasing.push(2.5L, 0.5L);
    assert((decreasing.fitted_values() == std::vector<long double>{1, 1}));
    decreasing.clear();
    assert(decreasing.empty());

    // 位置iから始まる区間の平均の最大値を、右端の位置から順に求める。
    sirkit::IntegerPAVA suffix;
    suffix.reserve(a.size());
    std::vector<long double> best(a.size());
    for (std::size_t i = a.size(); i-- > 0;)
    {
        suffix.push(a[i]);
        best[i] = suffix.blocks().back().mean();
    }
    assert(suffix.size() == a.size());
    assert((best == std::vector<long double>{3, 2.5L, 4, 2}));

    const auto absolute = sirkit::isotonic_regression_l1(a);
    assert(absolute.cost == 4);
    assert((absolute.values == std::vector<std::int64_t>{1, 1, 2, 2}));
    const auto down = sirkit::isotonic_regression_l1(std::array{1, 4}, std::array{1, 3}, IsotonicOrder::nonincreasing);
    assert((down.values == std::vector<std::int64_t>{4, 4}) && down.cost == 3);
}
