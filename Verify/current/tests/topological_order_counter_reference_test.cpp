// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Topological_Order_Counter.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Edge = std::pair<int, int>;

void check(int n, const std::vector<Edge> &edges)
{
    const sirkit::TopologicalOrderCounter orders(n, edges);
    assert(orders.size() == n);
    std::vector<int> perm(n), position(n);
    std::iota(perm.begin(), perm.end(), 0);
    std::uint64_t rank = 0;
    std::vector<std::vector<int>> sorted;
    do
    {
        for (int i = 0; i < n; ++i)
        {
            position[perm[i]] = i;
        }
        const bool valid = std::ranges::all_of(edges, [&](Edge edge)
                                               {
                                                   return position[edge.first] < position[edge.second];
                                               });
        if (valid)
        {
            assert(orders.order_at(rank) == perm);
            assert(orders.rank(perm) == rank);
            if (n <= 6)
            {
                sorted.push_back(perm);
            }
            ++rank;
        }
        else
        {
            assert(!orders.rank(perm));
        }
    } while (std::ranges::next_permutation(perm).found);
    // 同じ接頭辞が続く区間を列挙した全解から直接取り出す。
    for (int len = 0; len <= n; ++len)
    {
        for (std::size_t i = 0; i < sorted.size();)
        {
            auto prefix = std::span(sorted[i]).first(len);
            auto j = i + 1;
            while (j < sorted.size() && std::equal(prefix.begin(), prefix.end(), sorted[j].begin()))
            {
                ++j;
            }
            auto interval = orders.prefix_range(prefix);
            assert(interval && interval->first == i && interval->second == j);
            i = j;
        }
    }
    assert(orders.count() == rank);
    if (!rank)
    {
        assert(!orders.prefix_range({}));
    }
    assert(sirkit::count_topological_orders_mod(n, edges) == rank % 998244353);
    assert(sirkit::count_topological_orders_mod<2>(n, edges) == rank % 2);
    assert(sirkit::count_topological_orders_mod<3>(n, edges) == rank % 3);
    assert(sirkit::count_topological_orders_mod<1000000007>(n, edges) == rank % 1000000007);
    assert(!orders.order_at(rank));
}

template <typename Error, typename Func>
void check_error(Func func)
{
    bool found = false;
    try
    {
        func();
    }
    catch (const Error &)
    {
        found = true;
    }
    assert(found);
}
} // namespace

int main()
{
    for (const std::uint32_t value : {0U, 1U, 2U, 3U, 4U, 9U, 17U})
    {
        const bool expected = value == 2 || value == 3 || value == 17;
        assert(sirkit::detail::topological_order_prime(value) == expected);
    }
    check(0, {});
    check(1, {});
    check(2, {{0, 1}, {0, 1}});
    check(2, {{0, 0}});
    check(2, std::vector<Edge>(4, Edge{1, 0}));
    check(2, std::vector<Edge>(5, Edge{1, 0}));
    check(4, std::vector<Edge>(17, Edge{1, 2}));
    check(3, std::vector<Edge>(10, Edge{2, 2}));
    check(5, {{3, 1}, {3, 2}, {3, 4}, {1, 2}, {2, 4}, {1, 4}});
    assert(sirkit::count_topological_orders_mod<7>(6, {}) == 6);
    assert(sirkit::count_topological_orders_mod<7>(7, {}) == 0);
    // 反復する制約を含む 2 本の独立な鎖で、多項係数は 6 になる。
    std::vector<Edge> separate(16, {0, 1});
    separate.emplace_back(2, 3);
    assert(sirkit::count_topological_orders_mod(4, separate) == 6);

    check(3, {{0, 1}, {1, 2}, {2, 0}});
    check(5, {});
    // 推移辺の有無だけが異なる双子、同じ鎖に入る別の組、孤立点。
    check(6, {{4, 1}, {1, 0}, {1, 2}, {4, 0}, {0, 3}, {2, 3}, {2, 3}});
    for (unsigned graph = 0; graph < (1u << 12); ++graph)
    {
        std::vector<Edge> edges;
        int pos = 0;
        for (int u = 0; u < 4; ++u)
        {
            for (int v = 0; v < 4; ++v)
            {
                if (u != v && (graph >> pos++ & 1U))
                {
                    edges.emplace_back(u, v);
                }
            }
        }
        check(4, edges);
    }
    check(6, {{0, 1}, {1, 2}, {3, 4}, {4, 5}});
    std::mt19937 random(443157);
    for (int test = 0; test < 350; ++test)
    {
        const int n = static_cast<int>(random() % 8) + 1;
        std::vector<int> perm(n);
        std::iota(perm.begin(), perm.end(), 0);
        std::shuffle(perm.begin(), perm.end(), random);
        std::vector<Edge> edges;
        for (int u = 0; u < n; ++u)
        {
            for (int v = u + 1; v < n; ++v)
            {
                if (random() % 3 == 0)
                {
                    edges.emplace_back(perm[u], perm[v]);
                }
            }
        }
        if (test % 4 == 0 && !edges.empty())
        {
            const auto [u, v] = edges.front();
            edges.emplace_back(v, u);
        }
        check(n, edges);
    }
    const sirkit::TopologicalOrderCounter largest(20, {});
    constexpr std::uint64_t kFactorial20 = 2432902008176640000;
    assert(largest.count() == kFactorial20);
    std::vector<int> reverse(20);
    std::iota(reverse.rbegin(), reverse.rend(), 0);
    assert(largest.order_at(kFactorial20 - 1) == reverse);
    assert(largest.rank(reverse) == kFactorial20 - 1);
    const auto witness = largest.order_at(1972987208176640011);
    assert(witness && largest.rank(*witness) == 1972987208176640011);
    assert(!largest.order_at(kFactorial20));
    assert(!largest.rank({}));

    const sirkit::TopologicalOrderCounter two(2, {});
    assert(!two.rank(std::array{0, 0}));
    assert(!two.rank(std::array{-1, 0}));
    assert(!two.rank(std::array{0, 2}));

    // 20 頂点の空グラフで先頭を 19 に固定すると、末尾の 19! 通りを占める。
    auto block = largest.prefix_range(std::array{19});
    assert(block && block->first == kFactorial20 - kFactorial20 / 20 && block->second == kFactorial20);
    assert(!largest.prefix_range(std::array{19, 19}));
    assert(!two.prefix_range(std::array{1, 0, 1}));
    assert(!two.prefix_range(std::array{-1}));
    assert(!two.prefix_range(std::array{2}));
    const auto edges = std::vector<Edge>{{2, 0}, {0, 1}};
    auto saved = sirkit::TopologicalOrderCounter(3, edges);
    assert(!saved.prefix_range(std::array{0}));
    assert(saved.order_at(0) == std::vector<int>({2, 0, 1}));
    auto clone = saved;
    clone = largest;
    saved = std::move(clone);
    assert(clone.size() == 0 && clone.count() == 1 && clone.order_at(0) == std::vector<int>{});
    auto moved_range = clone.prefix_range({});
    assert(moved_range && moved_range->first == 0 && moved_range->second == 1);
    const auto &self = saved;
    saved = self;
    assert(saved.count() == kFactorial20 && saved.order_at(kFactorial20 - 1) == reverse);
    // 異なる番号の双子から始めても、順序数は同じで順位だけが異なる。
    std::vector<Edge> levels;
    for (int v = 0; v < 20; v += 2)
    {
        for (int w = 1; w < 20; w += 2)
        {
            levels.emplace_back(v, w);
        }
    }
    const sirkit::TopologicalOrderCounter layered(20, levels);
    constexpr std::uint64_t fact = 3628800;
    assert(layered.count() == fact * fact);
    for (std::uint64_t k : {0ULL, 1ULL, 998244353ULL, 13168189439999ULL})
    {
        auto word = layered.order_at(k);
        assert(word && layered.rank(*word) == k);
        auto r = layered.prefix_range(std::span(*word).first(10));
        assert(r && r->first == (k / fact) * fact && r->second == r->first + fact);
    }
    // 頂点数が20を超えても、一意な成分と弱連結成分の混ぜ方は数えられる。
    std::vector<Edge> chain, star;
    for (int i = 1; i < 25; ++i)
    {
        chain.emplace_back(i - 1, i);
        star.emplace_back(0, i);
    }
    chain.emplace_back(0, 1);
    assert(sirkit::count_topological_orders_mod<2>(25, chain) == 1);
    assert(sirkit::count_topological_orders_mod<4294967291U>(25, chain) == 1);
    assert(sirkit::count_topological_orders_mod<3>(26, chain) == 2);
    assert(sirkit::count_topological_orders_mod(26, chain) == 26);
    assert(sirkit::count_topological_orders_mod<2>(26, star) == 0);
    check_error<std::length_error>([&]
                                   {
                                       (void)sirkit::count_topological_orders_mod(25, star);
                                   });
    star.emplace_back(24, 0);
    assert(sirkit::count_topological_orders_mod(25, star) == 0);
    check_error<std::length_error>([]
                                   {
                                       (void)sirkit::count_topological_orders_mod(-1, {});
                                   });
#ifndef SKIP_RUNTIME_CHECKS
    check_error<std::length_error>([]
                                   {
                                       (void)sirkit::TopologicalOrderCounter(-1, {});
                                   });
    check_error<std::length_error>([]
                                   {
                                       (void)sirkit::TopologicalOrderCounter(21, {});
                                   });
    for (const Edge edge : std::vector<Edge>{{-1, 0}, {2, 0}, {0, -1}, {0, 2}})
    {
        check_error<std::out_of_range>([&]
                                       {
                                           (void)sirkit::TopologicalOrderCounter(2, std::span(&edge, 1));
                                       });
        auto invalid = std::vector<Edge>(4, {0, 1});
        invalid.push_back(edge);
        check_error<std::out_of_range>([&]
                                       {
                                           (void)sirkit::count_topological_orders_mod(2, invalid);
                                       });
        check_error<std::out_of_range>([&]
                                       {
                                           (void)sirkit::count_topological_orders_mod(2, std::span(&edge, 1));
                                       });
    }
#endif
}
