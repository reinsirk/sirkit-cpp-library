// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Terminal_Subtree_Counts.cpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <limits>
#include <random>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace
{
using Node = sirkit::TerminalSubtreeNode;
using Tree = std::vector<Node>;
using sirkit::count_terminal_subtrees;
constexpr auto kMax = std::numeric_limits<std::int32_t>::max();
constexpr std::array<std::int32_t, 7> kMods{1, 2, 6, 251, 998244353, 1000000006, kMax};

template <class Exception, class Operation>
void must_throw(Operation operation)
{
    bool caught = false;
    try
    {
        operation();
    }
    catch (const Exception &)
    {
        caught = true;
    }
    assert(caught);
}

// 連結な頂点集合をすべて列挙し、実際の次数から必要な葉の集合を記録する。
void all_leaves(Tree &tree)
{
    const int n = static_cast<int>(tree.size());
    std::vector<int> expected(1u << n);
    for (unsigned mask = 1; mask < expected.size(); ++mask)
    {
        std::array<int, 8> degree{};
        int edges = 0;
        for (int i = 1; i < n; ++i)
        {
            const int p = tree[i].parent;
            if ((mask >> i & 1) && (mask >> p & 1))
            {
                ++degree[i];
                ++degree[p];
                ++edges;
            }
        }
        if (edges + 1 == std::popcount(mask))
        {
            unsigned leaves = 0;
            for (int i = 0; i < n; ++i)
            {
                if ((mask >> i & 1) && degree[i] <= 1)
                {
                    leaves |= 1u << i;
                }
            }
            ++expected[leaves];
        }
    }
    // 許可した集合に含まれるすべての葉集合について足す。
    for (int i = 0; i < n; ++i)
    {
        for (unsigned mask = 0; mask < expected.size(); ++mask)
        {
            if (mask >> i & 1)
            {
                expected[mask] += expected[mask ^ (1u << i)];
            }
        }
    }
    for (unsigned mask = 0; mask < expected.size(); ++mask)
    {
        for (int i = 0; i < n; ++i)
        {
            tree[i].terminal = mask >> i & 1;
        }
        assert(count_terminal_subtrees(tree) == expected[mask]);
        const auto mod = kMods[mask % kMods.size()];
        assert(count_terminal_subtrees(std::span(tree), mod) == expected[mask] % mod);
    }
}

void enumerate(Tree &tree, int i)
{
    if (i == static_cast<int>(tree.size()))
    {
        all_leaves(tree);
        return;
    }
    for (int p = 0; p < i; ++p)
    {
        tree[i].parent = p;
        enumerate(tree, i + 1);
    }
}

// 子をちょうど 1 個選ぶ場合と 2 個以上選ぶ場合を分ける。
std::int32_t reference(const Tree &tree, std::int32_t mod)
{
    std::vector<std::uint64_t> one(tree.size()), more(tree.size());
    std::uint64_t total = 0;
    for (std::size_t i = tree.size(); i > 0;)
    {
        const auto [p, allowed] = tree[--i];
        const auto ways = (one[i] + more[i] + allowed) % mod;
        total += allowed ? ways : more[i];
        if (i)
        {
            more[p] = (more[p] + (one[p] + more[p]) * ways) % mod;
            one[p] = (one[p] + ways) % mod;
        }
    }
    return static_cast<std::int32_t>(total % mod);
}

void check_tree(const Tree &tree)
{
    for (auto mod : kMods)
    {
        const auto x = count_terminal_subtrees(tree, mod);
        assert(x >= 0 && x < mod);
        assert(x == reference(tree, mod));
    }
}

void check_limits()
{
    // 根とその子に、(2^1+1)(2^2+1)...(2^16+1) = 2^32-1 通りを用意する。
    // 最後に子を使わない 1 通りが加わり、掛ける値が 2^32 になる。
    Tree large{{-1, true}, {0, true}};
    for (const int parent : {0, 1})
    {
        for (int count = 1; count <= 16; count *= 2)
        {
            const int root = static_cast<int>(large.size());
            large.push_back({parent, true});
            large.insert(large.end(), count, Node{root, true});
        }
    }
    check_tree(large);
    for (const int leaves : {31, 32, 33, 63, 64, 65, 79})
    {
        Tree star(leaves + 1, Node{0, true});
        star[0] = {-1, false};
        check_tree(star);
        assert(count_terminal_subtrees(star, 2) == 1);
    }

    constexpr int n = 200000;
    Tree long_path(n);
    for (int i = 0; i < n; ++i)
    {
        long_path[i] = {i - 1, true};
    }
    constexpr auto intervals = std::int64_t{n} * (n + 1) / 2;
    assert(count_terminal_subtrees(long_path) == intervals % 998244353);
    long_path[0].terminal = false;
    assert(count_terminal_subtrees(long_path, kMax) == (intervals - n) % kMax);
}

void check_types()
{
    struct Other
    {
        int vertex;
        std::int64_t parent;
        int distance;
        unsigned char terminal;
    };
    const std::deque<Other> packed{{15, -1, 0, 0}, {8, 0, 4, 2}, {2, 0, 7, 1}, {10, 1, 3, 5}};
    // 4 頂点の道。葉にできる 3 頂点から両端を重複を許して選ぶ。
    assert(count_terminal_subtrees(packed) == 6);
    const Node a[]{{-1, true}, {0, false}, {1, true}, {1, true}};
    assert(count_terminal_subtrees(a, 6) == 1);
    // 同じ形のビューから、道と分岐のある木を値で返す。
    for (const int width : {1, 2, 3, 11})
    {
        const auto view = std::views::iota(0, 12) | std::views::transform([width](int i)
                                                                          {
                                                                              return Node{i ? (i - 1) / width : -1, i % 2 == 1};
                                                                          });
        const Tree owned(view.begin(), view.end());
        assert(count_terminal_subtrees(view) == reference(owned, 998244353));
    }
}

void check_invalid()
{
    for (auto mod : {0, -1, std::numeric_limits<std::int32_t>::min()})
    {
        must_throw<std::invalid_argument>([&]
                                          {
                                              (void)count_terminal_subtrees(Tree{}, mod);
                                          });
    }
    const auto huge = std::views::iota(std::size_t{0}, static_cast<std::size_t>(kMax) + 1) |
                      std::views::transform([](auto)
                                            {
                                                return Node{-1, false};
                                            });
    must_throw<std::length_error>([&]
                                  {
                                      (void)count_terminal_subtrees(huge);
                                  });
#ifndef SKIP_RUNTIME_CHECKS
    for (const Tree &bad : {Tree{{0, false}}, Tree{{-1, true}, {-1, true}},
                            Tree{{-1, true}, {1, false}, {0, true}},
                            Tree{{-1, false}, {2, true}, {0, false}, {1, false}},
                            Tree{{-1, false}, {0, true}, {0, true}, {-1, true}},
                            Tree{{-1, true}, {0, true}, {1, true}, {3, true}, {3, true}, {3, false}}})
    {
        must_throw<std::invalid_argument>([&]
                                          {
                                              (void)count_terminal_subtrees(bad, 1);
                                          });
    }
    struct Wide
    {
        std::int64_t parent;
        bool terminal;
    };
    const std::array invalid{Wide{-1, true}, Wide{std::int64_t{1} << 32, true}};
    must_throw<std::invalid_argument>([&]
                                      {
                                          (void)count_terminal_subtrees(invalid);
                                      });
#endif
}
} // namespace

int main([[maybe_unused]] int argc, [[maybe_unused]] char **argv)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (argc == 2 && std::string_view(argv[1]) == "invalid")
    {
        (void)count_terminal_subtrees(Tree{{-1, true}, {2, false}});
        return 1;
    }
#endif
    check_invalid();
    check_types();
    check_limits();
    Tree empty;
    all_leaves(empty);
    for (int n = 1; n <= 7; ++n)
    {
        Tree tree(n, Node{-1, false});
        enumerate(tree, 1);
    }
    std::mt19937 rng(3402026);
    for (int n : {4, 8, 15, 16, 17, 31, 32, 33, 63, 64, 65, 257, 2049})
    {
        for (int rep = 0; rep < 24; ++rep)
        {
            Tree tree(n);
            for (int i = 0; i < n; ++i)
            {
                tree[i] = {i ? static_cast<int>(rng() % i) : -1, (rng() & 1) != 0};
            }
            check_tree(tree);
        }
    }
}
