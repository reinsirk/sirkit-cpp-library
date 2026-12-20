// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Enumerate_Triangles.cpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <random>
#include <set>
#include <utility>
#include <vector>

int main()
{
    std::mt19937 random(16449);
    std::set<std::array<int, 3>> result;
    const auto visit = [&](int u, int v, int w)
    {
        std::array triangle{u, v, w};
        std::ranges::sort(triangle);
        assert(result.insert(triangle).second);
    };
    for (int n = 0; n < 23; ++n)
    {
        for (unsigned rate = 0; rate <= 24; ++rate)
        {
            result.clear();
            std::vector<std::pair<int, int>> edges;
            std::vector<std::vector<bool>> present(n, std::vector<bool>(n));
            for (int u = 0; u < n; ++u)
            {
                for (int v = u + 1; v < n; ++v)
                {
                    if (random() % 24 < rate)
                    {
                        if (random() & 1U)
                        {
                            edges.emplace_back(u, v);
                        }
                        else
                        {
                            edges.emplace_back(v, u);
                        }
                        present[u][v] = true;
                    }
                }
            }
            sirkit::enumerate_triangles(n, edges, visit);
            for (int u = 0; u < n; ++u)
            {
                for (int v = u + 1; v < n; ++v)
                {
                    for (int w = v + 1; w < n; ++w)
                    {
                        assert(result.contains({u, v, w}) == (present[u][v] && present[v][w] && present[u][w]));
                    }
                }
            }
        }
    }
    // 頂点番号に隙間を入れた完全グラフ。共通の出先が64個そろう場合と端数を通す。
    for (int size : {63, 64, 65, 128, 129})
    {
        std::vector<std::pair<int, int>> edges;
        for (int i = 0; i < size; ++i)
        {
            for (int j = 0; j < i; ++j) edges.emplace_back(2 * i, 2 * j);
        }
        edges.emplace_back(0, 1);
        edges.emplace_back(3, 2);
        std::ranges::shuffle(edges, random);
        result.clear();
        sirkit::enumerate_triangles(2 * size, edges, visit);
        assert(result.size() == static_cast<std::size_t>(size * (size - 1) * (size - 2) / 6));
        for (auto [a, b, c] : result) assert(((a | b | c) & 1) == 0);
    }
    // 両側の番号を交互に並べた完全二部グラフ。2辺の道は多いが三角形はない。
    {
        std::vector<std::pair<int, int>> edges;
        for (int i = 0; i < 130; i += 2)
            for (int j = 1; j < 130; j += 2) edges.emplace_back(i, j);
        result.clear();
        sirkit::enumerate_triangles(130, edges, visit);
        assert(result.empty());
    }
    // 葉同士の辺が多くても、残った三角形だけは列挙する。
    {
        std::vector<std::pair<int, int>> edges{{0, 1}, {1, 2}, {2, 0}};
        for (int i = 3; i < 203; i += 2) edges.emplace_back(i, i + 1);
        result.clear();
        sirkit::enumerate_triangles(203, edges, visit);
        assert(result.size() == 1 && result.contains({0, 1, 2}));
    }
    try
    {
        sirkit::enumerate_triangles(-1, {}, visit);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
#ifndef SKIP_RUNTIME_CHECKS
    for (const auto &bad : {std::pair{-1, 0}, {2, 0}, {0, -1}, {0, 2}})
    {
        try
        {
            sirkit::enumerate_triangles(2, {&bad, 1}, visit);
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
    for (auto bad : {std::pair{0, 0}, std::pair{0, 2}})
    {
        try
        {
            sirkit::enumerate_triangles(2, {&bad, 1}, visit);
            assert(false);
        }
        catch (const std::invalid_argument &)
        {
            assert(bad.second == 0);
        }
        catch (const std::out_of_range &)
        {
            assert(bad.second == 2);
        }
    }
#endif
}
