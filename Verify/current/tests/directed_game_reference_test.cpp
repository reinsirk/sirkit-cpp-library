// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Directed_Game.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <random>
#include <utility>
#include <vector>

namespace
{
using Edge = std::pair<int, int>;
using Outcome = sirkit::DirectedGameOutcome;

void check(int n, const std::vector<Edge> &edges)
{
    std::vector<std::vector<int>> adjacent(n);
    for (const auto &[u, v] : edges)
    {
        adjacent[u].push_back(v);
    }
    std::vector<Outcome> current(n, Outcome::draw);
    std::vector<int> length(n, -1);
    for (int limit = 0; limit <= n; ++limit)
    {
        const auto previous = current;
        for (int u = 0; u < n; ++u)
        {
            if (std::ranges::any_of(adjacent[u], [&](int v)
                                    {
                                        return previous[v] == Outcome::lose;
                                    }))
            {
                current[u] = Outcome::win;
            }
            else if (std::ranges::all_of(adjacent[u], [&](int v)
                                         {
                                             return previous[v] == Outcome::win;
                                         }))
            {
                current[u] = Outcome::lose;
            }
            if (length[u] == -1 && current[u] != Outcome::draw)
            {
                length[u] = limit;
            }
        }
    }

    const auto answer = sirkit::solve_directed_game(n, edges);
    assert(answer.size() == static_cast<std::size_t>(n));
    for (int u = 0; u < n; ++u)
    {
        const auto [outcome, plies, next] = answer[u];
        assert(outcome == current[u] && plies == length[u]);
        if (adjacent[u].empty())
        {
            assert(next == -1);
        }
        else
        {
            assert(std::ranges::find(adjacent[u], next) != adjacent[u].end());
            if (outcome == Outcome::draw)
            {
                const auto first = std::ranges::find_if(adjacent[u], [&](int v)
                                                        {
                                                            return current[v] == Outcome::draw;
                                                        });
                assert(first != adjacent[u].end() && next == *first);
            }
            else
            {
                assert(current[next] != outcome && current[next] != Outcome::draw);
                assert(length[next] == plies - 1);
            }
        }
    }
}

void check_ties()
{
    // 終端は頂点番号順。0 に入る辺の順序で、一手勝ちになる 6 と 5 の確定順が決まる。
    std::vector<Edge> edges{{4, 2}, {4, 1}, {6, 0}, {5, 0}, {3, 5}, {3, 6}, {8, 6}, {8, 8}, {8, 7}, {7, 8}};
    check(9, edges);
    const auto first = sirkit::solve_directed_game(9, edges);
    assert(first[4].next == 1 && first[3].next == 5 && first[8].next == 8);
    std::swap(edges[2], edges[3]);
    const auto second = sirkit::solve_directed_game(9, edges);
    assert(second[3].next == 6 && first[3].next == 5);

    // 入辺が3本を超えた後も、並行辺を含めた順序と本数を保つ。
    edges = {{1, 0}, {2, 0}, {1, 0}, {4, 0}, {3, 0}, {5, 0}, {6, 5}, {6, 5}, {6, 4}, {6, 3}, {6, 2}, {6, 1}};
    for (int copies = 1; copies <= 64; copies *= 2)
    {
        check(7, edges);
        const auto answer = sirkit::solve_directed_game(7, edges);
        assert(answer[6].plies == 2 && answer[6].next == 5);
        if (copies < 64)
        {
            edges.insert(edges.end(), copies, {6, 4});
        }
    }
}

void check_small_graphs()
{
    for (unsigned mask = 0; mask < 512; ++mask)
    {
        std::vector<Edge> edges;
        for (int i = 0; i < 9; ++i)
        {
            if ((mask >> i) & 1U)
            {
                edges.emplace_back(i / 3, i % 3);
            }
        }
        check(3, edges);
        std::ranges::reverse(edges);
        check(3, edges);
    }
}

void check_path()
{
    constexpr int kVertices = 200001;
    std::vector<Edge> edges;
    edges.reserve(kVertices - 1);
    for (int u = 0; u < kVertices - 1; ++u)
    {
        edges.emplace_back(u, u + 1);
    }
    const auto positions = sirkit::solve_directed_game(kVertices, edges);
    for (int u = 0; u < kVertices; ++u)
    {
        const int plies = kVertices - 1 - u;
        assert(positions[u].outcome == (plies % 2 ? Outcome::win : Outcome::lose));
        assert(positions[u].plies == plies && positions[u].next == (plies ? u + 1 : -1));
    }
}
} // namespace

int main()
{
    check(0, {});
    check_ties();
    check_small_graphs();
    check_path();
    check(3, std::vector<Edge>(48, {0, 0}));
    check(6, {{0, 1}, {1, 4}, {5, 4}, {3, 1}, {3, 2}, {2, 3}});
    check(5, {{0, 1}, {0, 2}, {1, 3}, {2, 2}, {4, 0}});
    check(4, {{3, 1}, {2, 0}, {1, 0}, {0, 2}, {1, 0}});
    check(4, {});
    check(7, {{0, 0}, {0, 1}, {2, 1}, {1, 4}, {1, 3}, {3, 4}, {5, 6}, {6, 5}, {5, 6}});
    check(5, {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {0, 2}});
    std::mt19937 rng(592748);
    for (int trial = 0; trial < 1400; ++trial)
    {
        const int n = 1 + rng() % 10;
        const int m = rng() % 23;
        std::vector<Edge> edges;
        for (int i = 0; i < m; ++i)
        {
            edges.emplace_back(rng() % n, rng() % n);
        }
        check(n, edges);
    }

#ifndef SKIP_RUNTIME_CHECKS
    int rejected = 0;
    try
    {
        (void)sirkit::solve_directed_game(-1, {});
    }
    catch (const std::invalid_argument &)
    {
        ++rejected;
    }
    for (const auto &edge : std::array{Edge{-1, 0}, Edge{1, 0}, Edge{0, -1}, Edge{0, 1}})
    {
        try
        {
            (void)sirkit::solve_directed_game(1, std::span(&edge, 1));
        }
        catch (const std::out_of_range &)
        {
            ++rejected;
        }
    }
    try
    {
        const std::array edges{Edge{0, 0}, Edge{0, 0}, Edge{0, 0}, Edge{0, 2}};
        (void)sirkit::solve_directed_game(2, edges);
    }
    catch (const std::out_of_range &)
    {
        ++rejected;
    }
    assert(rejected == 6);
#endif
}
