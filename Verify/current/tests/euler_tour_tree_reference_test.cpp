// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Euler_Tour_Tree.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Value = std::int64_t;
using Forest = sirkit::EulerTourTree<>;

struct Reference
{
    std::vector<std::vector<bool>> edges;
    std::vector<Value> values;

    std::vector<int> side(int v, int parent) const
    {
        std::vector<bool> visited(edges.size());
        std::vector<int> seen{v};
        visited[v] = true;
        for (std::size_t i = 0; i < seen.size(); ++i)
        {
            const int u = seen[i];
            for (int to = 0; to < static_cast<int>(edges.size()); ++to)
            {
                if (edges[u][to] && !visited[to] && (u != v || to != parent))
                {
                    visited[to] = true;
                    seen.push_back(to);
                }
            }
        }
        return seen;
    }

    bool connected(int a, int b) const
    {
        const auto vertices = side(a, -1);
        return std::find(vertices.begin(), vertices.end(), b) != vertices.end();
    }

    bool link(int a, int b)
    {
        if (connected(a, b))
        {
            return false;
        }
        edges[a][b] = edges[b][a] = true;
        return true;
    }

    bool cut(int a, int b)
    {
        if (!edges[a][b])
        {
            return false;
        }
        edges[a][b] = edges[b][a] = false;
        return true;
    }

    void add(int v, int parent, Value delta)
    {
        for (int u : side(v, parent))
        {
            values[u] += delta;
        }
    }

    Value sum(int v, int parent) const
    {
        Value result = 0;
        for (int u : side(v, parent))
        {
            result += values[u];
        }
        return result;
    }
};

template <class Exception>
void expect_error(const auto &operation)
{
    try
    {
        operation();
        assert(false);
    }
    catch (const Exception &)
    {
    }
}

void simulate(int n, std::mt19937 &random)
{
    std::vector<Value> initial(n);
    for (auto &value : initial)
    {
        value = static_cast<Value>(random() % 201) - 100;
    }
    Forest work(n, initial);
    Reference simple{std::vector<std::vector<bool>>(n, std::vector<bool>(n)), initial};
    int components = n;
    for (int q = 0; q < 620; ++q)
    {
        const int v = static_cast<int>(random() % n), p = static_cast<int>(random() % n);
        const auto delta = static_cast<Value>(random() % 201) - 100;
        switch (random() % 10)
        {
        case 0:
        case 1:
        {
            const bool linked = simple.link(v, p);
            assert(work.link(v, p) == linked);
            components -= linked;
            break;
        }
        case 2:
        case 3:
        {
            const bool cut = simple.cut(v, p);
            assert(work.cut(v, p) == cut);
            components += cut;
            break;
        }
        case 4:
            work.add(v, delta);
            simple.values[v] += delta;
            break;
        case 5:
            work.component_add(v, delta);
            simple.add(v, -1, delta);
            break;
        case 6:
            assert(work.component_sum(v) == simple.sum(v, -1));
            break;
        case 7:
            assert(work.subtree_add(v, p, delta) == simple.edges[v][p]);
            if (simple.edges[v][p])
            {
                simple.add(v, p, delta);
            }
            break;
        case 8:
            if (simple.edges[v][p])
            {
                assert(work.subtree_sum(v, p) == simple.sum(v, p));
                assert(work.subtree_sum(p, v) == simple.sum(p, v));
            }
            else
            {
                assert(!work.subtree_sum(v, p));
            }
            break;
        default:
            assert(work.connected(v, p) == simple.connected(v, p));
            break;
        }
        assert(work.get(v) == simple.values[v]);
        assert(work.size() == n && work.component_count() == components);
    }
    for (int v = 0; v < n; ++v)
    {
        assert(work.get(v) == simple.values[v]);
        for (int p = 0; p < n; ++p)
        {
            assert(work.connected(v, p) == simple.connected(v, p));
        }
    }
}

void CheckDeferredAdditions()
{
    constexpr int hubs = 8;
    constexpr int n = hubs * 3;
    Forest work(n);
    Reference simple{std::vector<std::vector<bool>>(n, std::vector<bool>(n)), std::vector<Value>(n)};
    std::vector<std::pair<int, int>> edges;
    // 先に各中心の二つの欄を埋めてから、中心同士を結ぶ。
    for (int i = 0; i < hubs; ++i)
    {
        edges.emplace_back(i, i + hubs);
        edges.emplace_back(i, i + 2 * hubs);
    }
    for (int i = 1; i < hubs; ++i)
    {
        edges.emplace_back(i - 1, i);
    }
    for (auto [a, b] : edges)
    {
        assert(work.link(a, b) && simple.link(a, b));
    }
    assert(!work.cut(0, hubs - 1));
    std::mt19937 random(72405);
    for (int step = 0; step < 160; ++step)
    {
        work.component_add(0, 3);
        simple.add(0, -1, 3);
        assert(work.component_sum(0) == simple.sum(0, -1));
        for (int i = 0; i < 12; ++i)
        {
            auto [a, b] = edges[random() % edges.size()];
            if (i % 2)
            {
                std::swap(a, b);
            }
            assert(work.subtree_add(a, b, i - 6));
            simple.add(a, b, i - 6);
        }

        // 加算の直後に辺を外し、別の端点間でつなぎ直す。
        auto &[a, b] = step == 0 ? edges.back() : edges[random() % edges.size()];
        assert(work.cut(b, a) && simple.cut(a, b));
        assert(!work.subtree_sum(a, b));
        work.component_add(b, -4);
        simple.add(b, -1, -4);
        const auto left = simple.side(a, -1), right = simple.side(b, -1);
        a = left[random() % left.size()];
        b = right[random() % right.size()];
        assert(work.link(b, a) && simple.link(a, b));
        if (step % 8 == 7)
        {
            for (auto [u, v] : edges)
            {
                assert(work.subtree_sum(u, v) == simple.sum(u, v));
                assert(work.subtree_sum(v, u) == simple.sum(v, u));
            }
            for (int v = 0; v < n; ++v)
            {
                assert(work.get(v) == simple.values[v]);
            }
        }
    }
}

// 非負の値の最大値を取る。-1 が単位元で、集約から一つの値を引くことはできない。
struct Maximum
{
    int value = -1;

    explicit Maximum() = default;
    Maximum(const Maximum &) = default;
    Maximum &operator=(const Maximum &) = default;
    Maximum &operator=(Maximum &&) = delete;

    explicit Maximum(int v) noexcept
        : value(v)
    {
    }

    Maximum &operator+=(const Maximum &other) noexcept
    {
        value = std::max(value, other.value);
        return *this;
    }

    friend Maximum operator*(Maximum a, Maximum count) noexcept
    {
        return count.value ? a : Maximum{};
    }
};

void CheckLeaf()
{
    std::vector<std::pair<int, int>> edges{{1, 0}, {0, 2}, {3, 0}, {4, 0}};
    sirkit::EulerTourTree<Maximum> work(5, {}, edges);
    assert(work.subtree_sum(0, 1)->value == -1);
    assert(work.subtree_add(1, 0, Maximum(80)));
    assert(work.subtree_sum(1, 0)->value == 80);
    assert(work.subtree_sum(0, 1)->value == -1);
    work.component_add(2, Maximum(7));
    assert(work.subtree_add(0, 1, Maximum(30)));
    assert(work.subtree_sum(0, 1)->value == 30);
    assert(work.cut(0, 3) && work.link(3, 1));
    assert(work.subtree_sum(0, 1)->value == 30);
    assert(work.subtree_add(1, 0, Maximum(60)));
    assert(work.get(3).value == 60 && work.get(1).value == 80);
    assert(work.cut(1, 0) && work.link(3, 4));
    assert(work.subtree_sum(3, 1)->value == 60);
    assert(work.subtree_sum(4, 3)->value == 30);
}

void CheckInitialForests()
{
    std::mt19937 random(8251);
    for (int n = 1; n <= 42; ++n)
    {
        std::vector<Value> values(n);
        std::iota(values.begin(), values.end(), -17);
        Reference simple{std::vector<std::vector<bool>>(n, std::vector<bool>(n)), values};
        std::vector<std::pair<int, int>> edges;
        for (int v = 1; v < n; ++v)
        {
            if (random() % 6 == 0)
            {
                continue;
            }
            const int p = static_cast<int>(random() % v);
            assert(simple.link(p, v));
            auto &edge = edges.emplace_back(p, v);
            if (random() % 2)
            {
                std::swap(edge.first, edge.second);
            }
        }
        std::shuffle(edges.begin(), edges.end(), random);
        Forest work(n, values, edges);
        assert(work.component_count() == n - static_cast<int>(edges.size()));
        for (int v = 0; v < n; ++v)
        {
            assert(work.component_sum(v) == simple.sum(v, -1));
        }
        for (auto [a, b] : edges)
        {
            assert(work.subtree_sum(b, a) == simple.sum(b, a));
            assert(work.cut(b, a));
            assert(work.component_sum(a) == simple.sum(a, b));
            assert(work.link(a, b));
        }
    }
}

void CheckBulkBuild()
{
    const Forest empty(0, {}, {});
    assert(empty.size() == 0 && empty.component_count() == 0);
    const std::vector<Value> values{10, 20, 30, 40, 50, 60, 70, 80};
    // 巡回列の中央が往路で、復路はその直下にない。同じ辺を続けて照会する。
    const std::vector<std::pair<int, int>> path{{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 6}, {6, 7}};
    Forest chain(8, values, path);
    assert(chain.subtree_sum(6, 5) == 150);
    assert(chain.subtree_sum(6, 5) == 150);
    const std::vector<std::pair<int, int>> edges{{0, 3}, {1, 4}, {1, 0}, {0, 2}, {5, 6}};
    sirkit::EulerTourTree forest(8, values, edges);
    assert(forest.component_count() == 3);
    assert(forest.component_sum(2) == 150 && forest.component_sum(5) == 130 && forest.get(7) == 80);
    assert(forest.subtree_sum(0, 1) == 80 && forest.subtree_sum(1, 0) == 70);
    assert(forest.subtree_add(1, 0, -10));
    assert(forest.cut(0, 1) && !forest.cut(0, 1));
    assert(forest.component_sum(0) == 80 && forest.component_sum(1) == 50);
    assert(forest.link(3, 6));
    assert(forest.subtree_sum(6, 3) == 130 && forest.subtree_sum(3, 6) == 80);
    assert(forest.cut(3, 6) && !forest.connected(3, 6));
    expect_error<std::invalid_argument>([] { Forest(1, {}, std::array{std::pair{0, 0}}); });
#ifndef SKIP_RUNTIME_CHECKS
    expect_error<std::invalid_argument>([] { Forest(3, {}, std::array{std::pair{0, 0}}); });
    expect_error<std::invalid_argument>([]
    {
        Forest(4, {}, std::array{std::pair{0, 1}, std::pair{1, 0}});
    });
    expect_error<std::out_of_range>([] { Forest(3, {}, std::array{std::pair{1, 3}}); });
#endif
}
} // namespace

int main()
{
    CheckBulkBuild();
    CheckInitialForests();
    CheckLeaf();
    CheckDeferredAdditions();
    Forest empty(0);
    assert(empty.size() == 0 && empty.component_count() == 0);
    Forest work(1);
    assert(work.connected(0, 0));
    assert(!work.link(0, 0) && !work.cut(0, 0));
    assert(!work.subtree_add(0, 0, 3) && !work.subtree_sum(0, 0));
    work.add(0, -10);
    assert(work.component_sum(0) == -10);
    work.component_add(0, 20);
    assert(work.get(0) == 10);

    Forest chain(4, std::array<Value, 4>{1, 10, 100, 1000});
    assert(chain.link(3, 2) && chain.link(1, 0) && chain.link(2, 1));
    assert(!chain.link(0, 3));
    assert(chain.subtree_sum(2, 1) == 1100 && chain.subtree_sum(1, 2) == 11);
    assert(chain.subtree_add(2, 1, 17));
    chain.component_add(3, -3);
    Forest copy = chain;
    assert(copy.cut(1, 2));
    assert(copy.link(0, 3));
    assert(chain.subtree_sum(2, 1) == 1128);
    assert(copy.subtree_sum(0, 3) == 5);
    copy.add(2, 30);
    assert(chain.component_sum(3) == 1133 && copy.component_sum(0) == 1163);
    Forest moved(std::move(copy));
    assert(copy.size() == 0 && copy.component_count() == 0);
    copy = std::move(moved);
    assert(copy.component_sum(0) == 1163);
    assert(moved.size() == 0 && moved.component_count() == 0);
    copy.swap(work);
    assert(copy.get(0) == 10 && work.component_sum(0) == 1163);
    work = chain;
    assert(work.component_sum(0) == 1133 && chain.component_sum(1) == 1133);

    std::mt19937 random(8638805);
    for (int trial = 0; trial < 310; ++trial)
    {
        simulate(1 + static_cast<int>(random() % 28), random);
    }

    expect_error<std::length_error>([]
                                    {
                                        static_cast<void>(Forest(-1));
                                    });
    expect_error<std::length_error>([]
                                    {
                                        static_cast<void>(Forest(std::numeric_limits<int>::max()));
                                    });
    expect_error<std::invalid_argument>([]
                                        {
                                            static_cast<void>(Forest(3, std::array<Value, 2>{}));
                                        });
#ifndef SKIP_RUNTIME_CHECKS
    expect_error<std::out_of_range>([&]
                                    {
                                        static_cast<void>(empty.get(0));
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        static_cast<void>(work.connected(-1, 0));
                                    });
#endif
}
