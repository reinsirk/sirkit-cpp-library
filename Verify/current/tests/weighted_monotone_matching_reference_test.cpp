// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Weighted_Monotone_Matching.cpp"
#include "../../../DataStructure/Segment_Tree.cpp"
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
std::int64_t brute_force(const std::vector<sirkit::WeightedMatchEdge> &edges)
{
    std::int64_t best = 0;
    for (std::size_t mask = 1; mask < (std::size_t{1} << edges.size()); ++mask)
    {
        std::vector<sirkit::WeightedMatchEdge> selected;
        std::int64_t weight = 0;
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            if (((mask >> i) & 1) != 0)
            {
                selected.push_back(edges[i]);
                weight += edges[i].weight;
            }
        }
        std::ranges::sort(selected, {}, &sirkit::WeightedMatchEdge::left);
        const auto conflict = std::adjacent_find(selected.begin(), selected.end(), [](auto a, auto b)
        {
            return a.left >= b.left || a.right >= b.right;
        });
        if (conflict == selected.end())
        {
            best = std::max(best, weight);
        }
    }
    return best;
}

using Edge = sirkit::WeightedMatchEdge;
using Edges = std::vector<Edge>;
using Weight = std::int64_t;
constexpr auto kMaximum = std::numeric_limits<Weight>::max();
constexpr auto kMinimum = std::numeric_limits<Weight>::min();
constexpr auto kLast = std::numeric_limits<std::size_t>::max();

void check(const Edges &edges, Weight expected)
{
    const auto result = sirkit::maximum_weight_monotone_matching(edges);
    assert(result.weight == expected);
    Weight total = 0;
    for (std::size_t i = 0; i < result.indices.size(); ++i)
    {
        const auto &edge = edges.at(result.indices[i]);
        if (i != 0)
        {
            const auto &previous = edges.at(result.indices[i - 1]);
            assert(previous.left < edge.left && previous.right < edge.right);
        }
        assert(edge.weight >= 0 && edge.weight <= kMaximum - total);
        total += edge.weight;
    }
    assert(total == result.weight);
}

void check_overflow(const Edges &edges)
{
    try
    {
        static_cast<void>(sirkit::maximum_weight_monotone_matching(edges));
        assert(false);
    }
    catch (const std::overflow_error &)
    {
    }
}

Weight quadratic(Edges edges)
{
    std::ranges::sort(edges, {}, &Edge::left);
    std::vector<Weight> scores(edges.size());
    Weight best = 0;
    for (std::size_t i = 0; i < edges.size(); ++i)
    {
        for (std::size_t j = 0; j < i; ++j)
        {
            if (edges[j].left < edges[i].left && edges[j].right < edges[i].right)
            {
                scores[i] = std::max(scores[i], scores[j]);
            }
        }
        scores[i] += edges[i].weight;
        best = std::max(best, scores[i]);
    }
    return best;
}

void check_orders(std::mt19937 &rng)
{
    for (const auto n : {63, 64, 65, 127, 128, 129, 511, 512, 513, 1025})
    {
        Edges edges(n);
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            edges[i] = {i / 4, rng() % n, 7};
        }
        const auto best = quadratic(edges);
        check(edges, best);
        std::shuffle(edges.begin(), edges.end(), rng);
        check(edges, best);
        for (auto &edge : edges)
        {
            edge.left = kLast - (n - edge.left) * 1237;
            edge.right = kLast - (n - edge.right) * 1733;
        }
        check(edges, best);
        for (auto &edge : edges)
        {
            edge.weight = static_cast<Weight>(rng() % 113) - 41;
        }
        const auto mixed = quadratic(edges);
        check(edges, mixed);
        std::ranges::sort(edges, {}, &Edge::left);
        check(edges, mixed);
    }
}

void check_sparse_coordinates()
{
    // 同じ位置の添字をまとめる途中で、比較ソートへ切り替える境界をまたぐ。
    constexpr std::size_t n = 1024;
    for (const auto first : {0U, 441U, 442U, 443U, 927U})
    {
        Edges edges(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            auto x = (i % 2) * (kLast / 3);
            if (first <= i && i < first + 87)
            {
                x = kLast / 2 + (i - first) * 91;
            }
            edges[i] = {x, i % 11, static_cast<Weight>(i % 9) - 2};
        }
        edges[n - 2].left = kLast;
        edges[n - 1].left = 0;
        const auto best = quadratic(edges);
        check(edges, best);
        for (auto &edge : edges)
        {
            std::swap(edge.left, edge.right);
        }
        check(edges, best);
    }
    // 区間分けを始める境界の前後。左右の順位が一致するため、すべての候補を選べる。
    for (const auto size : {16383U, 16384U, 16385U})
    {
        Edges edges(size);
        Weight total = 0;
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            const auto rank = (i * 7) % size;
            const auto weight = size == 16384 ? Weight{11} : static_cast<Weight>(rank % 7 + 1);
            edges[i] = {rank * (kLast / (size + 1)), kLast - (size - rank) * 91, weight};
            total += weight;
        }
        check(edges, total);
    }
}

void check_word_boundaries()
{
    // 長さ2の末尾を別の語へ移しても、長さ3の末尾は残る。
    Edges short_moves(130, Edge{0, 0, 1});
    short_moves.insert(short_moves.end(), {{1, 64, 1}, {2, 65, 1}, {3, 2, 1}, {4, 63, 1}, {5, 64, 1}});
    check(short_moves, 4);
    // 同じ左位置で隣り合う三つの末尾を動かす。更新の順序を入れ替えても長さは変わらない。
    Edges simultaneous(194, Edge{0, 0, 11});
    simultaneous.insert(simultaneous.end(), {{1, 64, 11}, {2, 128, 11}, {3, 192, 11}, {4, 190, 11},
                                            {4, 126, 11}, {4, 62, 11}, {5, 191, 11}});
    check(simultaneous, 55);
    std::reverse(simultaneous.end() - 4, simultaneous.end() - 1);
    check(simultaneous, 55);
    // 空のブロックをまたいで探索し、末尾の移動で上の層まで空になる場合。
    for (const auto width : {63U, 64U, 65U, 4095U, 4096U, 4097U, 266305U})
    {
        Edges edges(width, Edge{0, 0, 13});
        edges.push_back({1, width - 1, 13});
        edges.push_back({2, width > 65 ? width - 65 : width / 2, 13});
        edges.push_back({3, 1, 13});
        edges.push_back({4, width - 1, 13});
        check(edges, 39);
    }
}
} // namespace

int main()
{
    std::mt19937 rng(231090);
    for (std::size_t trial = 0; trial < 290; ++trial)
    {
        Edges edges(trial % 12);
        for (auto &edge : edges)
        {
            edge = {rng() % 6, rng() % 6, static_cast<Weight>(rng() % 21) - 10};
        }
        check(edges, brute_force(edges));
    }
    check({{0, 0, kMaximum}, {1, 1, kMinimum}}, kMaximum);
    check({{0, 0, kMaximum - 1}, {1, 1, 1}, {2, 2, 0}}, kMaximum);
    check({{0, 0, kMaximum - 1}, {0, 1, kMaximum - 3}, {1, 1, 1}}, kMaximum);
    check({{0, 0, kMaximum / 2}, {0, 1, kMaximum / 2}, {1, 1, kMaximum / 2}}, kMaximum - 1);
    check({{kLast, kLast, kMaximum}, {0, 0, kMinimum}, {0, kLast, kMaximum}}, kMaximum);
    check({{1, 0, -1}, {0, 0, -2}}, 0);
    check({{1, 2, 0}, {0, 3, 0}}, 0);
    check({{0, 2, 4}, {1, 1, 9}, {2, 0, 2}}, 9);
    check({{0, 0, 2}, {0, 1, 3}, {0, 2, 4}, {1, 2, 5}}, 8);
    check({{0, 0, 1}, {1, 0, 1}, {1, 1, 1}}, 2);
    check({{0, 0, 1}, {0, 2, 1}, {1, 1, 1}}, 2);
    check_overflow({{0, 0, kMaximum}, {1, 1, 1}});
    check_overflow({{0, 0, kMaximum}, {1, 2, 1}, {2, 1, 5}});
    check_overflow({{1, 1, kMaximum}, {0, 1, kMaximum}, {0, 0, kMaximum}});
    check_overflow({{0, 0, kMaximum}, {0, 1, kMaximum}, {1, 1, kMaximum}});
    check_orders(rng);
    check_sparse_coordinates();
    check_word_boundaries();
}
