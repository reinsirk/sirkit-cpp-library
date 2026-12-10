// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Fixed_Link_Monge_Shortest_Path.cpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <memory>
#include <random>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
using Weight = std::int64_t;

template <class Cost>
void CheckAllCounts(int n, Cost cost)
{
    constexpr Weight kUnreachable = std::numeric_limits<Weight>::max();
    std::vector<Weight> previous(n, kUnreachable);
    previous[0] = 0;
    for (int k = 1; k < n; ++k)
    {
        std::vector<Weight> next(n, kUnreachable);
        for (int to = k; to < n; ++to)
        {
            for (int from = k - 1; from < to; ++from)
            {
                if (previous[from] != kUnreachable)
                {
                    next[to] = std::min(next[to], previous[from] + cost(from, to));
                }
            }
        }
        const auto result = sirkit::fixed_link_monge_shortest_path(n, k, cost);
        assert(result.vertices.size() == static_cast<std::size_t>(k) + 1);
        assert(result.vertices.front() == 0 && result.vertices.back() == n - 1);
        Weight weight = 0;
        for (int i = 0; i < k; ++i)
        {
            const int from = result.vertices[i];
            const int to = result.vertices[i + 1];
            assert(0 <= from && from < to && to < n);
            weight += cost(from, to);
        }
        assert(weight == result.weight && weight == next.back());
        previous.swap(next);
    }
}

struct ExactWeight
{
    Weight value = 0;

    ExactWeight operator+(ExactWeight other) const { return {value + other.value}; }
    ExactWeight operator-(ExactWeight other) const { return {value - other.value}; }
    bool operator<(ExactWeight other) const { return value < other.value; }
};

void CheckContracts()
{
    const auto zero = sirkit::fixed_link_monge_shortest_path(1, 0, [](int, int) -> Weight {
        assert(false);
        return 0;
    });
    assert(zero.weight == 0 && zero.vertices == std::vector<int>{0});

    int calls = 0;
    const auto direction = sirkit::fixed_link_monge_shortest_path(2, 1, [&](int from, int to) -> Weight {
        ++calls;
        assert(from == 0 && to == 1);
        return std::numeric_limits<Weight>::min();
    });
    assert(calls == 1 && direction.weight == std::numeric_limits<Weight>::min());
    assert((direction.vertices == std::vector<int>{0, 1}));

    auto cost = [scale = std::make_unique<Weight>(3)](int from, int to) mutable {
        const Weight length = to - from;
        return ExactWeight{(*scale) * length * length};
    };
    const auto custom = sirkit::fixed_link_monge_shortest_path(5, 2, std::move(cost));
    static_assert(std::is_same_v<decltype(custom.weight), ExactWeight>);
    assert(custom.weight.value == 24 && (custom.vertices == std::vector<int>{0, 2, 4}));

    const auto narrow = sirkit::fixed_link_monge_shortest_path(7, 3, [](int from, int to) -> std::int16_t {
        return static_cast<std::int16_t>((to - from) * (to - from));
    });
    static_assert(std::is_same_v<decltype(narrow.weight), std::int16_t>);
    assert(narrow.weight == 12);

#ifndef SKIP_RUNTIME_CHECKS
    for (const auto &[n, k] : std::array{std::pair{0, 0}, std::pair{-1, 1}, std::pair{1, -1},
                                       std::pair{1, 1}, std::pair{3, 0}, std::pair{3, 4}})
    {
        bool rejected = false;
        try
        {
            static_cast<void>(sirkit::fixed_link_monge_shortest_path(n, k, [](int, int) { return 0; }));
        }
        catch (const std::invalid_argument &)
        {
            rejected = true;
        }
        assert(rejected);
    }
#endif
}

void CheckBundledOperations()
{
    const auto weight = [](int, int) -> Weight { return 0; };
    const auto better = [](int, int, int) { return false; };
    assert(sirkit::monge_shortest_paths(0, weight).distances.empty());
    assert(sirkit::smawk(0, 2, better).empty());
    assert((sirkit::smawk(2, 0, better) == std::vector<int>{-1, -1}));

#ifndef SKIP_RUNTIME_CHECKS
    bool rejected = false;
    try
    {
        static_cast<void>(sirkit::monge_shortest_paths(-1, weight));
    }
    catch (const std::invalid_argument &)
    {
        rejected = true;
    }
    assert(rejected);
    for (const auto &[h, w] : std::array{std::pair{-1, 2}, std::pair{2, -1}})
    {
        rejected = false;
        try
        {
            static_cast<void>(sirkit::smawk(h, w, better));
        }
        catch (const std::invalid_argument &)
        {
            rejected = true;
        }
        assert(rejected);
    }
#endif
    constexpr auto kMax = static_cast<std::size_t>(std::numeric_limits<int>::max());
    assert(sirkit::detail::CheckedMinPlusLength(kMax, 1) == std::numeric_limits<int>::max());
    for (const auto &[n, m] : std::array{std::pair{kMax + 1, std::size_t{1}}, std::pair{kMax, std::size_t{2}}})
    {
        bool rejected = false;
        try
        {
            static_cast<void>(sirkit::detail::CheckedMinPlusLength(n, m));
        }
        catch (const std::length_error &)
        {
            rejected = true;
        }
        assert(rejected);
    }
}

void CheckRandom()
{
    std::mt19937 random(812813);
    for (int trial = 0; trial < 220; ++trial)
    {
        const int n = 2 + random() % 36;
        std::vector<Weight> x(n), row_offset(n), column_offset(n);
        std::vector<std::vector<Weight>> surface(n, std::vector<Weight>(n));
        for (int i = 0; i < n; ++i)
        {
            row_offset[i] = static_cast<Weight>(random() % 17) - 10;
            column_offset[i] = static_cast<Weight>(random() % 17) - 10;
            if (i == 0)
            {
                continue;
            }
            x[i] = x[i - 1] + random() % 4;
            for (int j = 1; j < n; ++j)
            {
                surface[i][j] = surface[i - 1][j] + surface[i][j - 1] -
                                 surface[i - 1][j - 1] - random() % 4;
            }
        }
        CheckAllCounts(n, [&](int from, int to) -> Weight {
            assert(0 <= from && from < to && to < n);
            if (trial % 4 == 0)
            {
                return 0;
            }
            const Weight length = x[to] - x[from];
            return length * length + row_offset[from] + column_offset[to] +
                   (trial % 4 == 1 ? surface[from][to] : 0);
        });
    }
}
} // namespace

int main()
{
    CheckContracts();
    CheckBundledOperations();
    CheckAllCounts(19, [](int from, int to) -> Weight { return 12 - 3 * (to - from); });
    CheckRandom();
}
