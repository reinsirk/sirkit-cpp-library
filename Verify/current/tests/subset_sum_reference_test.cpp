// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Subset_Sum.cpp"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <vector>

int main()
{
    // 前半は2+3と5、後半は7+11と18で、それぞれ合計の半分を作れる。
    const std::vector<std::size_t> parts{2, 3, 5, 7, 11, 18};
    const std::vector<std::int64_t> weights(parts.begin(), parts.end());
    const sirkit::MeetInMiddleSubsetSum halves(weights);
    assert(halves.count_exact(23) == 4);
    const auto total = std::accumulate(weights.begin(), weights.end(), std::int64_t{0});
    std::int64_t best = 0;
    for (std::int64_t target = 0; target <= total; ++target)
    {
        const auto exact = sirkit::subset_sum(parts, static_cast<std::size_t>(target));
        assert(exact.has_value() == (halves.count_exact(target) != 0));
        if (exact)
        {
            best = target;
        }
        const auto selected = halves.select_max_at_most(target);
        assert(selected && selected->sum == best);
    }

    std::mt19937 random(6176);
    for (std::size_t n = 0; n <= 12; ++n)
    {
        for (int trial = 0; trial < 60; ++trial)
        {
            std::vector<std::size_t> values(n);
            for (auto &value : values)
            {
                value = random() % 136;
            }
            const auto target = random() % 400;
            bool expected = false;
            for (std::size_t mask = 0; mask != (std::size_t{1} << n); ++mask)
            {
                std::size_t sum = 0;
                for (std::size_t bit = 0; bit < n; ++bit)
                {
                    if ((mask >> bit) & 1)
                    {
                        sum += values[bit];
                    }
                }
                expected |= sum == target;
            }
            const auto result = sirkit::subset_sum(values, target);
            assert(bool(result) == expected);
            if (result)
            {
                assert(std::ranges::is_sorted(*result));
                assert(std::ranges::adjacent_find(*result) == result->end());
                std::size_t sum = 0;
                for (auto i : *result)
                {
                    assert(i < n);
                    sum += values[i];
                }
                assert(sum == target);
            }
        }
    }
    const std::vector<std::size_t> words{0, 63, 64, 65, 128, 128, 4096};
    for (auto target : {0, 63, 64, 65, 127, 128, 129, 255, 256, 257, 4096, 4288})
    {
        const auto result = sirkit::subset_sum(words, target);
        assert(result);
        std::size_t sum = 0;
        for (auto index : *result)
        {
            sum += words[index];
        }
        assert(sum == static_cast<std::size_t>(target));
    }
    assert(!sirkit::subset_sum(words, 5000));
    // 埋まったワードを更新対象から外した後も、シフト元としては参照する。
    std::vector<std::size_t> dense(191, 1);
    dense.push_back(128);
    const auto chosen = sirkit::subset_sum(dense, 319);
    assert(chosen && chosen->size() == dense.size());
    for (std::size_t i = 0; i < dense.size(); ++i) assert((*chosen)[i] == i);

    // 合計が目標を超えても、下位の未到達部分が後から必要になる。
    std::vector<std::size_t> sparse(400, 64);
    assert(!sirkit::subset_sum(sparse, 8193));
    sparse.push_back(1);
    const auto exact = sirkit::subset_sum(sparse, 8193);
    assert(exact && exact->size() == 129 && exact->back() == 400);
    const auto enormous = std::numeric_limits<std::size_t>::max();
    try
    {
        sirkit::subset_sum({&enormous, 1}, enormous);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
}
