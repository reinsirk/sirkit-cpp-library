// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Virtual_Tree.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Edge = std::pair<int, int>;

template<class Exception, class Operation>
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

void check_nodes(const sirkit::VirtualTree &tree, const std::vector<Edge> &edges, int root,
                 const std::vector<int> &terminals)
{
    const auto actual = tree.build(terminals);
    if (terminals.empty())
    {
        assert(actual.empty());
        return;
    }
    const auto n = edges.size() + 1;
    std::vector<std::vector<int>> adjacency(n);
    for (const auto &[u, v] : edges)
    {
        adjacency[u].push_back(v);
        adjacency[v].push_back(u);
    }
    std::vector<int> queue{root}, parent(n, -1), depth(n);
    parent[root] = root;
    for (std::size_t i = 0; i < queue.size(); ++i)
    {
        const int v = queue[i];
        for (const int to : adjacency[v])
        {
            if (parent[to] == -1)
            {
                queue.push_back(to);
                parent[to] = v;
                depth[to] = depth[v] + 1;
            }
        }
    }
    const auto lca = [&](int a, int b) {
        while (depth[a] > depth[b])
        {
            a = parent[a];
        }
        while (depth[b] > depth[a])
        {
            b = parent[b];
        }
        while (a != b)
        {
            a = parent[a];
            b = parent[b];
        }
        return a;
    };
    std::vector<unsigned char> selected(n);
    std::vector<int> unique;
    for (int v : terminals)
    {
        if (!selected[v])
        {
            selected[v] = 1;
            unique.push_back(v);
        }
    }
    auto expected = selected;
    for (int a : unique)
    {
        for (int b : unique)
        {
            expected[lca(a, b)] = 1;
        }
    }
    const auto marked = std::count(expected.begin(), expected.end(), 1);
    assert(actual.size() == static_cast<std::size_t>(marked));
    // 元の木を DFS でたどり、残る頂点の順序と、親までの辺数を確かめる。
    std::vector<int> stack{root};
    std::size_t i = 0;
    while (!stack.empty())
    {
        const int current = stack.back();
        stack.pop_back();
        for (const int to : adjacency[current])
        {
            if (to != parent[current])
            {
                stack.push_back(to);
            }
        }
        if (!expected[current])
        {
            continue;
        }
        const auto &[v, p, length, terminal] = actual[i];
        assert(v == current);
        assert(terminal == (selected[v] != 0));
        int toward_root = parent[v];
        while (toward_root != v && toward_root != parent[toward_root] && !expected[toward_root])
        {
            toward_root = parent[toward_root];
        }
        if (toward_root == v || !expected[toward_root])
        {
            assert(i == 0 && p == -1 && length == 0);
        }
        else
        {
            assert(p >= 0 && static_cast<std::size_t>(p) < i);
            assert(actual[p].vertex == toward_root && length == depth[v] - depth[toward_root]);
        }
        ++i;
    }
    assert(i == actual.size());
}

void check_path(const sirkit::VirtualTree &tree, std::vector<int> terminals)
{
    const auto nodes = tree.build(terminals);
    std::sort(terminals.begin(), terminals.end());
    terminals.erase(std::unique(terminals.begin(), terminals.end()), terminals.end());
    assert(nodes.size() == terminals.size());
    for (std::size_t i = 0; i < nodes.size(); ++i)
    {
        const auto &[v, p, length, terminal] = nodes[i];
        assert(v == terminals[i] && terminal && p == static_cast<int>(i) - 1);
        assert(length == (i == 0 ? 0 : terminals[i] - terminals[i - 1]));
    }
}
}

int main()
{
    const sirkit::VirtualTree empty(0, {});
    assert(empty.build({}).empty());
    must_throw<std::length_error>([] { const sirkit::VirtualTree tree(-1, {}); });
#ifndef SKIP_RUNTIME_CHECKS
    must_throw<std::invalid_argument>([] { const sirkit::VirtualTree tree(0, {}, 1); });
    must_throw<std::invalid_argument>([] {
        const std::array edges{Edge{0, 0}};
        const sirkit::VirtualTree tree(0, edges);
    });
    must_throw<std::invalid_argument>([] { const sirkit::VirtualTree tree(1, {}, -1); });
    must_throw<std::invalid_argument>([] { const sirkit::VirtualTree tree(1, {}, 1); });
    must_throw<std::invalid_argument>([] { const sirkit::VirtualTree tree(2, {}); });
    for (const auto &bad : {Edge{-1, 0}, Edge{2, 0}, Edge{0, -1}, Edge{0, 2}, Edge{0, 0}})
    {
        must_throw<std::invalid_argument>([&] { const sirkit::VirtualTree tree(2, std::span(&bad, 1)); });
    }
    const std::array triangle{Edge{0, 1}, Edge{1, 2}, Edge{2, 0}};
    must_throw<std::invalid_argument>([&] { const sirkit::VirtualTree tree(4, triangle); });
    must_throw<std::invalid_argument>([&] { const sirkit::VirtualTree tree(4, triangle, 3); });
    const std::array parallel{Edge{0, 1}, Edge{1, 0}};
    must_throw<std::invalid_argument>([&] { const sirkit::VirtualTree tree(3, parallel); });
    const std::array invalid_negative{-1}, invalid_high{0};
    must_throw<std::out_of_range>([&] { static_cast<void>(empty.build(invalid_negative)); });
    must_throw<std::out_of_range>([&] { static_cast<void>(empty.build(invalid_high)); });
#endif

    std::mt19937 random(20261128);
    for (int n = 1; n <= 36; ++n)
    {
        std::vector<Edge> edges;
        for (int v = 1; v < n; ++v)
        {
            edges.emplace_back(v, static_cast<int>(random() % v));
        }
        for (int query = 0; query < 80; ++query)
        {
            const int root = static_cast<int>(random() % n);
            const sirkit::VirtualTree tree(n, edges, root);
            std::vector<int> terminals(random() % (n + 2));
            for (int &v : terminals)
            {
                v = static_cast<int>(random() % n);
            }
            check_nodes(tree, edges, root, terminals);
        }
    }

    for (const int n : {255, 4097})
    {
        std::vector<Edge> edges;
        for (int v = 1; v < n; ++v)
        {
            edges.emplace_back(v, (v - 1) / 2);
        }
        std::shuffle(edges.begin(), edges.end(), random);
        const int root = n - 1;
        const sirkit::VirtualTree tree(n, edges, root);
        for (int k : {1, 2, 16, 17, 31, 32, 33, 63, 64, 65, 127, 128, 129})
        {
            std::vector<int> terminals(k);
            for (int &v : terminals)
            {
                v = static_cast<int>(random() % n);
            }
            check_nodes(tree, edges, root, terminals);
        }
        if (n == 4097)
        {
            // 元の番号の単調性と、行きがけ順の単調性は一致するとは限らない。
            for (const int k : {32, 33, 63, 126, 127, 128})
            {
                std::vector<int> selected(k);
                for (int i = 0; i < k; ++i)
                {
                    selected[i] = i * 29;
                }
                check_nodes(tree, edges, root, selected);
                std::reverse(selected.begin(), selected.end());
                check_nodes(tree, edges, root, selected);
                // 密な指定に切り替わる前後で、末尾の同じ番号だけをまとめても結果は同じ。
                std::vector<int> tail(selected.begin(), selected.begin() + 17);
                tail.resize(k + 1, selected[16]);
                check_nodes(tree, edges, root, tail);
                selected.back() = selected[k - 2];
                check_nodes(tree, edges, root, selected);
                std::reverse(selected.begin(), selected.end());
                check_nodes(tree, edges, root, selected);
            }
        }
        // A dense request with few distinct leaves. The same LCA can occur in many pairs.
        std::vector<int> repeated_leaves;
        for (int i = 0; i < 2 * n; ++i)
        {
            repeated_leaves.push_back(n / 2 + (i % 16) * (n / 32));
        }
        check_nodes(tree, edges, root, repeated_leaves);
        if (n == 255)
        {
            std::vector<int> all(n);
            std::iota(all.begin(), all.end(), 0);
            check_nodes(tree, edges, root, all);
        }
    }

    // 各枝の葉だけを指定すると、根から続く 33 頂点がすべて追加される。
    // 辺順を反転し、保留する祖先が最大になる場合と、すぐに位置が決まる場合を調べる。
    std::vector<Edge> comb;
    std::vector<int> leaves;
    for (int i = 0; i < 33; ++i)
    {
        comb.emplace_back(i, i + 33);
        leaves.push_back(i + 33);
        comb.emplace_back(i, i == 32 ? 66 : i + 1);
    }
    leaves.push_back(66);
    for (int pass = 0; pass < 2; ++pass)
    {
        const sirkit::VirtualTree tree(67, comb);
        assert(tree.build(leaves).size() == 67);
        check_nodes(tree, comb, 0, leaves);
        check_nodes(tree, comb, 0, {0, 32, 33, 64, 65, 66});
        std::reverse(comb.begin(), comb.end());
    }

    constexpr int kLarge = 200000;
    std::vector<Edge> path;
    path.reserve(kLarge - 1);
    for (int v = 1; v < kLarge; ++v)
    {
        path.emplace_back(v - 1, v);
    }
    const sirkit::VirtualTree chain(kLarge, path);
    check_path(chain, {kLarge - 1, 0, kLarge - 1});
    check_path(chain, {kLarge - 1, 0});
    check_path(chain, {32, 32});
    check_path(chain, {31, 32});
    check_path(chain, {0, 63});
    check_path(chain, {31, 64});
    check_path(chain, {32, 127});
    check_path(chain, std::vector<int>(32, 17));
    check_path(chain, {17, 17, 19, 17});
#ifndef SKIP_RUNTIME_CHECKS
    const std::array bad_middle{17, kLarge, 17}, bad_last{-1, -1, -1};
    must_throw<std::out_of_range>([&] { static_cast<void>(chain.build(bad_middle)); });
    must_throw<std::out_of_range>([&] { static_cast<void>(chain.build(bad_last)); });
#endif

    // 道では、頂点番号の昇順で直前の指定頂点が親になる。
    for (int k : {33, 129, 6249, 6250, 6251, kLarge})
    {
        std::vector<int> terminals(k);
        for (int i = 0; i < k; ++i)
        {
            terminals[i] = i * (kLarge / k);
        }
        check_path(chain, terminals);
        std::reverse(terminals.begin(), terminals.end());
        check_path(chain, terminals);
        std::shuffle(terminals.begin(), terminals.end(), random);
        check_path(chain, terminals);
    }
    std::vector<int> repeated;
    for (int i = 0; i < 1023; ++i)
    {
        repeated.push_back((i % 48) * 256);
    }
    check_path(chain, repeated);
    std::fill(repeated.begin() + 48, repeated.end(), 0);
    check_path(chain, repeated);
    for (std::size_t i = 0; i < repeated.size(); ++i)
    {
        repeated[i] = i % 2 == 0 ? 65537 : 31;
    }
    check_path(chain, repeated);
    for (int i = 0; i < static_cast<int>(repeated.size()); ++i)
    {
        repeated[i] = (i / 4 % 4) * 4096 + (i % 4) * 64 + i % 16;
    }
    check_path(chain, repeated);
    // 32 ビットの積の上位 11 ビットが一致し、重複を調べる表で同じ位置を使う番号。
    constexpr std::array collision{0, 1597, 4181, 5778, 8362, 10946, 12543, 15127};
    for (std::size_t i = 0; i < repeated.size(); ++i)
    {
        repeated[i] = collision[i % collision.size()];
    }
    check_path(chain, repeated);
#ifndef SKIP_RUNTIME_CHECKS
    repeated.back() = kLarge;
    must_throw<std::out_of_range>([&] { static_cast<void>(chain.build(repeated)); });
    repeated.assign(kLarge, 12);
    repeated.back() = -1;
    must_throw<std::out_of_range>([&] { static_cast<void>(chain.build(repeated)); });
#endif
    check_path(chain, std::vector<int>(kLarge, 12));
}
