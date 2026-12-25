// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_DIAMETER_TWO_THREE_COLORING_DEFINED
#define SIRKIT_DIAMETER_TWO_THREE_COLORING_REFERENCE_SOURCE "../../../Graph/Diameter_Two_Three_Coloring.cpp"
#include SIRKIT_DIAMETER_TWO_THREE_COLORING_REFERENCE_SOURCE
#undef SIRKIT_DIAMETER_TWO_THREE_COLORING_REFERENCE_SOURCE
#endif
#include <algorithm>
#include <array>
#include <cassert>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Edges = std::vector<std::pair<int, int>>;
using Solver = sirkit::detail::DiameterTwoThreeColoring;
using sirkit::three_coloring_diameter_two;

template <class Exception>
void expect_error(const auto &run)
{
    try
    {
        run();
        assert(false);
    }
    catch (const Exception &)
    {
    }
}

// 頂点番号順に各色を試す。伝播・2-SAT・被覆をいずれも使わない。
bool brute(int n, const Edges &edges, const std::vector<int> &allowed)
{
    std::vector<int> colors(n);
    const auto dfs = [&](auto &self, int v) -> bool
    {
        if (v == n) return true;
        for (int c = 0; c < 3; ++c)
        {
            if (!allowed.empty() && !(allowed[v] & (1 << c))) continue;
            colors[v] = c;
            bool ok = true;
            for (auto [x, y] : edges)
            {
                if (std::max(x, y) == v && colors[x] == colors[y]) ok = false;
            }
            if (ok && self(self, v + 1)) return true;
        }
        return false;
    };
    return dfs(dfs, 0);
}

void verify(int n, const Edges &edges, const std::vector<int> &allowed, bool force_cover = false)
{
    const bool expected = brute(n, edges, allowed);
    const auto check = [&](const Solver::Answer &answer)
    {
        assert(answer.has_value() == expected);
        if (!answer) return;
        assert(answer->size() == static_cast<std::size_t>(n));
        for (int v = 0; v < n; ++v)
        {
            const int c = (*answer)[v];
            assert(0 <= c && c < 3);
            assert(allowed.empty() || (allowed[v] & (1 << c)));
        }
        for (auto [u, v] : edges) assert((*answer)[u] != (*answer)[v]);
    };
    check(three_coloring_diameter_two(n, edges, allowed));
    if (force_cover)
    {
        const auto graph = Solver(n, edges);
        auto mask = allowed.empty() ? std::vector<int>(n, 7) : allowed;
        if (graph.propagate(mask)) check(graph.search(mask, 0, false));
    }
}

void small_graphs()
{
    std::mt19937 rng(120219);
    for (int n = 0; n <= 6; ++n)
    {
        for (int code = 0; code < (1 << (n * (n - 1) / 2)); ++code)
        {
            Edges edges;
            int i = 0;
            std::vector<int> closed(n);
            for (int u = 0; u < n; ++u)
            {
                closed[u] |= 1 << u;
                for (int v = 0; v < u; ++v)
                {
                    if ((code >> i++) & 1)
                    {
                        closed[u] |= 1 << v;
                        closed[v] |= 1 << u;
                        edges.emplace_back(u, v);
                    }
                }
            }
            bool valid = true;
            for (int a : closed)
                for (int b : closed) valid &= (a & b) != 0;
            if (!valid) continue;
            verify(n, edges, {}, n <= 5);
            const int assignments = n <= 3 ? 1 << (3 * n) : 2;
            for (int t = 0; t < assignments; ++t)
            {
                std::vector<int> allowed(n);
                for (int u = 0; u < n; ++u)
                    allowed[u] = n <= 3 ? (t >> (3 * u)) & 7 : 1 + static_cast<int>(rng() % 7);
                verify(n, edges, allowed, n <= 5);
            }
        }
    }
}

void prediction_layers()
{
    // 星の葉をすべて色0にした点の次数は37。葉1個だけ別の色にした点の次数は1。
    // 閾値は36なので、前者は第2層、後者は第1層で取り除かれる。
    Edges edges;
    Solver::Sample labels;
    for (int i = 0; i < 37; ++i)
    {
        edges.emplace_back(i, 37);
        labels.emplace_back(i, 1);
    }
    const auto star = Solver(38, edges);
    const std::vector<int> mask(38, 7);
    const auto original = labels;
    assert(star.alive(mask, labels, 1));
    assert(!star.alive(mask, labels, 2));
    assert(labels == original);
    assert(star.predict(mask, labels) == 1);
    assert(labels.back().second == 2);
    assert(!star.alive(mask, labels, 1));
    assert(!star.alive(mask, labels, 2));
    std::reverse(labels.begin(), labels.end() - 1);
    assert(star.predict(mask, labels) == 1);

    // 頂点1,2,3が三角形。0から各頂点へ、色1,2だけを許す中継点を別々に置く。
    // 0を色0に固定し、三角形の全頂点で色0を落とすと失敗。標本を増やすと成功する。
    const Edges spokes{{1, 2}, {2, 3}, {3, 1}, {0, 4}, {0, 5}, {0, 6}, {1, 4}, {2, 5}, {3, 6}};
    const auto graph = Solver(7, spokes);
    const std::vector<int> lists{7, 7, 7, 7, 6, 6, 6};
    verify(7, spokes, lists, true);
    const auto answer = graph.cover(lists, Solver::Votes(7, {11, 0, 0}));
    assert(answer && (*answer)[0] == 0 && (*answer)[1] == 0);
    for (auto [u, v] : spokes) assert((*answer)[u] != (*answer)[v]);
    for (int i = 0; i < 7; ++i) assert(lists[i] & (1 << (*answer)[i]));
}

void structured_graphs()
{
    // 反対側が2色になった後も、候補が3色ある側の頂点は互いに隣接しない。
    Edges complete_bipartite;
    for (int u = 0; u < 120; ++u)
        for (int v = 120; v < 240; ++v) complete_bipartite.emplace_back(u, v);
    const auto answer = three_coloring_diameter_two(240, complete_bipartite);
    assert(answer);
    for (auto [u, v] : complete_bipartite) assert((*answer)[u] != (*answer)[v]);

    // 車輪の中心と違う2色で外周を交互に塗れるのは、外周の長さが偶数のときだけ。
    for (int n : {1000, 1001})
    {
        Edges wheel;
        for (int v = 1; v < n; ++v)
        {
            wheel.emplace_back(0, v);
            wheel.emplace_back(v, v + 1 == n ? 1 : v + 1);
        }
        const auto colors = three_coloring_diameter_two(n, wheel);
        assert(colors.has_value() == (n % 2 == 1));
        if (colors)
            for (auto [u, v] : wheel) assert((*colors)[u] != (*colors)[v]);
    }
}

void boundary()
{
    verify(1, {{0, 0}}, {});
    verify(2, {{0, 1}, {1, 0}, {0, 1}}, {7, 7}, true);
    verify(4, {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {2, 3}, {3, 1}}, {7, 6, 6, 6}, true);
    verify(5, {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 0}}, {}, true);
    const Edges disconnected;
    expect_error<std::invalid_argument>([&] { (void)Solver(2, disconnected).search({7, 7}, 0, true); });
    expect_error<std::length_error>([] { (void)three_coloring_diameter_two(-1, {}); });
    expect_error<std::length_error>([] { (void)three_coloring_diameter_two(std::numeric_limits<int>::max(), {}); });
#ifndef SKIP_RUNTIME_CHECKS
    // 同梱する2-SATの変数番号も上端を含まない。
    expect_error<std::out_of_range>([] { sirkit::TwoSat(2).force(2, true); });
    expect_error<std::invalid_argument>([] { (void)three_coloring_diameter_two(2, {}, std::array{7}); });
    for (int mask : {-1, 8})
        expect_error<std::invalid_argument>([&] { (void)three_coloring_diameter_two(1, {}, std::array{mask}); });
    for (auto [u, v] : Edges{{-1, 0}, {0, -1}, {2, 0}, {0, 2}})
        expect_error<std::out_of_range>([&] { (void)three_coloring_diameter_two(2, Edges{{u, v}}); });
#endif
}
} // namespace

int main()
{
    boundary();
    small_graphs();
    structured_graphs();
    prediction_layers();
}
