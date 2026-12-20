// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_TREE_DISTANCE_FREQUENCY_DEFINED
#include "../../../Graph/Tree_Distance_Frequency.cpp"
#include "../../../Graph/Centroid_Decomposition.cpp"
#include "../../../Math/NTT.cpp"
#endif

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>

namespace
{
using sirkit::Graph;
using Frequency = std::vector<std::int64_t>;

void add_edge(Graph &graph, int a, int b)
{
    graph[a].push_back(b);
    graph[b].push_back(a);
}

Frequency reference(const Graph &graph)
{
    const auto n = graph.size();
    Frequency answer(n);
    for (std::size_t start = 0; start < n; ++start)
    {
        std::vector<int> distance(n, -1);
        std::vector<std::size_t> queue{start};
        distance[start] = 0;
        for (std::size_t i = 0; i < queue.size(); ++i)
        {
            const auto v = queue[i];
            if (start < v)
            {
                ++answer[distance[v]];
            }
            for (int to : graph[v])
            {
                if (distance[to] < 0)
                {
                    distance[to] = distance[v] + 1;
                    queue.push_back(static_cast<std::size_t>(to));
                }
            }
        }
    }
    return answer;
}

void check_path_star(int path, int leaves)
{
    Graph graph(path + leaves);
    for (int v = 1; v < path; ++v)
    {
        add_edge(graph, v - 1, v);
    }
    for (int v = path; v < path + leaves; ++v)
    {
        add_edge(graph, 0, v);
    }
    const auto actual = sirkit::tree_distance_frequency(graph);
    assert(actual.size() == graph.size() && actual[0] == 0);
    for (int d = 1; d < path + leaves; ++d)
    {
        std::int64_t expected = std::max(path - d, 0);
        if (d <= path)
        {
            expected += leaves;
        }
        if (d == 2)
        {
            expected += std::int64_t{leaves} * (leaves - 1) / 2;
        }
        assert(actual[d] == expected);
    }
}

void check_two_brooms()
{
    constexpr int kHandle = 1200;
    constexpr int kLeaves = 35000;
    constexpr int kOneSide = kHandle + kLeaves;
    Graph graph(1 + 2 * kOneSide);
    for (int start : {1, 1 + kOneSide})
    {
        add_edge(graph, 0, start);
        for (int i = 1; i < kHandle; ++i)
        {
            add_edge(graph, start + i - 1, start + i);
        }
        for (int v = start + kHandle; v < start + kOneSide; ++v)
        {
            add_edge(graph, start + kHandle - 1, v);
        }
    }

    // 最長の道を別に置き、2本のほうきの積で第2の法が必要になるようにする。
    constexpr int tail = kHandle + 2;
    int parent = 0;
    for (int i = 0; i < tail; ++i)
    {
        graph.emplace_back();
        const int v = static_cast<int>(graph.size()) - 1;
        add_edge(graph, parent, v);
        parent = v;
    }
    Frequency expected(graph.size());
    expected[2] = std::int64_t{kLeaves} * (kLeaves - 1);
    std::vector<int> multiplicity(2 * (kHandle + 1) + 1, 1);
    multiplicity.front() = kLeaves;
    multiplicity.back() = kLeaves;
    for (std::size_t a = 0; a < multiplicity.size(); ++a)
    {
        for (std::size_t b = a + 1; b < multiplicity.size(); ++b)
        {
            expected[b - a] += std::int64_t{multiplicity[a]} * multiplicity[b];
        }
    }
    for (int i = 1; i <= tail; ++i)
    {
        expected[i] += tail + 1 - i;
        for (int j = 1; j <= kHandle; ++j) expected[i + j] += 2;
        expected[i + kHandle + 1] += 2 * kLeaves;
    }
    assert(expected[2 * (kHandle + 1)] > 998244353);
    assert(sirkit::tree_distance_frequency(graph) == expected);
}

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
} // namespace

int main()
{
    using sirkit::tree_distance_frequency;
    assert(tree_distance_frequency({}).empty());
    assert(tree_distance_frequency(Graph(1)) == Frequency{0});
    const sirkit::CentroidDecomposition tree(Graph{{1}, {0, 2}, {1}});
    assert(tree.depth(1) == 0 && tree.component_size(1) == 3);
    using Edges = std::vector<std::pair<int, int>>;
    assert(tree_distance_frequency(0, {}).empty());
    assert(tree_distance_frequency(3, Edges{{0, 2}, {1, 2}}) == Frequency({0, 2, 1}));
    check_path_star(1, 1);
    check_path_star(25000, 0);
    check_path_star(1, 60000);
    check_path_star(35000, 41000);
    check_two_brooms();
    // 横枝の幅と間隔を変え、別の位置に付いた枝の距離も全点 BFS と照合する。
    for (int width : {1, 9, 16, 17})
    {
        Graph graph(660);
        for (int i = 1; i < 660; ++i) add_edge(graph, i - 1, i);
        for (int i = 0; i <= 500; i += 2)
        {
            int parent = i;
            for (int j = 0; j <= (i / 2) % width; ++j)
            {
                graph.emplace_back();
                const int v = static_cast<int>(graph.size()) - 1;
                add_edge(graph, parent, v);
                parent = v;
            }
        }
        assert(tree_distance_frequency(graph) == reference(graph));
    }

    // 経路上の異なる位置、同じ位置、等高の横枝を混ぜる。
    for (int count : {3, 6, 12, 40})
    {
        Graph graph(800);
        for (int i = 1; i < 800; ++i)
        {
            add_edge(graph, i - 1, i);
        }
        for (int i = 0; i < count; ++i)
        {
            int parent = i < 3 ? 0 : 7 * i;
            const int length = i < 3 ? 160 : 1 + i * 31 % 65;
            for (int j = 0; j < length; ++j)
            {
                graph.emplace_back();
                const int v = static_cast<int>(graph.size()) - 1;
                add_edge(graph, parent, v);
                parent = v;
            }
        }
        const auto expected = reference(graph);
        assert(tree_distance_frequency(graph) == expected);
        // 変換長の上限を小さくし、分割した積の加算も照合する。
        assert(sirkit::detail::TreeDistanceCounter<128>{}.run(graph) == expected);
    }

    std::mt19937 random(2975337);
    for (int n = 2; n <= 48; ++n)
    {
        for (int trial = 0; trial < 30; ++trial)
        {
            Graph graph(n);
            std::vector<int> perm(n);
            std::iota(perm.begin(), perm.end(), 0);
            std::shuffle(perm.begin(), perm.end(), random);
            Edges edges;
            for (int v = 1; v < n; ++v)
            {
                const int p = perm[random() % v];
                edges.emplace_back(perm[v], p);
                add_edge(graph, perm[v], p);
            }
            const auto expected = reference(graph);
            assert(tree_distance_frequency(graph) == expected);
            assert(tree_distance_frequency(n, edges) == expected);
        }
    }

    expect_error<std::length_error>([]
                                    {
                                        sirkit::detail::check_tree_distance_frequency_size(sirkit::detail::TreeDistanceNtt::max_length() + 1);
                                    });
#ifndef SKIP_RUNTIME_CHECKS
    expect_error<std::invalid_argument>([] { tree_distance_frequency(-1, {}); });
    expect_error<std::invalid_argument>([] { tree_distance_frequency(2, {}); });
    for (auto edge : Edges{{-1, 0}, {2, 0}, {0, -1}, {0, 2}, {0, 0}})
    {
        expect_error<std::invalid_argument>([&] { tree_distance_frequency(2, Edges{edge}); });
    }
    for (const auto &graph : {Graph{{-1}}, Graph{{0}}, Graph{{1}, {}}, Graph{{2}, {}},
                              Graph{{1, 1}, {0, 0}}, Graph(2), Graph{{1, 2}, {0, 2}, {0, 1}}})
    {
        expect_error<std::invalid_argument>([&]
                                            {
                                                static_cast<void>(tree_distance_frequency(graph));
                                            });
    }
#endif
}
