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
    do
    {
        for (int i = 0; i < n; ++i)
        {
            position[perm[i]] = i;
        }
        const bool valid = std::ranges::all_of(edges, [&](Edge edge)
                                              { return position[edge.first] < position[edge.second]; });
        if (valid)
        {
            assert(orders.order_at(rank) == perm);
            assert(orders.rank(perm) == rank);
            ++rank;
        }
        else
        {
            assert(!orders.rank(perm));
        }
    } while (std::ranges::next_permutation(perm).found);
    assert(orders.count() == rank);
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
    check(3, {{0, 1}, {1, 2}, {2, 0}});
    check(5, {});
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
    check_error<std::length_error>([&] { (void)sirkit::count_topological_orders_mod(25, star); });
    star.emplace_back(24, 0);
    assert(sirkit::count_topological_orders_mod(25, star) == 0);
    check_error<std::length_error>([] { (void)sirkit::count_topological_orders_mod(-1, {}); });
#ifndef SKIP_RUNTIME_CHECKS
    check_error<std::length_error>([] { (void)sirkit::TopologicalOrderCounter(-1, {}); });
    check_error<std::length_error>([] { (void)sirkit::TopologicalOrderCounter(21, {}); });
    for (const Edge edge : std::vector<Edge>{{-1, 0}, {2, 0}, {0, -1}, {0, 2}})
    {
        check_error<std::out_of_range>([&] { (void)sirkit::TopologicalOrderCounter(2, std::span(&edge, 1)); });
        check_error<std::out_of_range>([&] { (void)sirkit::count_topological_orders_mod(2, std::span(&edge, 1)); });
    }
#endif
}
