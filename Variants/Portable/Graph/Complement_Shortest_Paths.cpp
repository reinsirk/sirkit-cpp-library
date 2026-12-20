// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Complement_Shortest_Paths.cpp
// 参考（距離ごとの経路数の集計）: https://atcoder.jp/contests/abc319/editorial/7121
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/complement_shortest_paths.md
//
// API一覧
// complement_bfs(n,edges,source=0,modulus=0): 無向補グラフで幅優先探索。頂点番号は[0,n)。
// edgesは元の無向辺。自己辺・平行辺は結果に影響しない。n=0ならsource=0として空の配列を返す。
// ComplementBfsResult{distance,parent,paths}: 辺数距離、1つの最短経路での直前の頂点、最短経路数。
// 到達不能の距離・直前頂点は-1。始点の直前頂点も-1。経路数はmodulusでの剰余、到達不能なら0。
// modulus=0なら経路数を数えずpathsは空。補辺を作らずO(n+m)時間・領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_COMPLEMENT_SHORTEST_PATHS_DEFINED
#define SIRKIT_COMPLEMENT_SHORTEST_PATHS_DEFINED

struct ComplementBfsResult
{
    std::vector<int> distance;
    std::vector<int> parent;
    std::vector<std::uint64_t> paths;
};

inline ComplementBfsResult complement_bfs(int n, std::span<const std::pair<int, int>> edges,
                                          int source = 0, std::uint64_t modulus = 0)
{
    if (n < 0)
    {
        throw std::length_error("complement_bfs: negative vertex count");
    }
#ifndef SKIP_RUNTIME_CHECKS
    if (source < 0 || source >= std::max(n, 1))
    {
        throw std::out_of_range("complement_bfs: source vertex");
    }
#endif
    std::vector<int> neighbor_of(n, -1);
    bool has_inner_edge = false;
    for (const auto &[u, v] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("complement_bfs: edge endpoint");
        }
#endif
        if (u == source)
        {
            neighbor_of[v] = source;
        }
        else if (v == source)
        {
            neighbor_of[u] = source;
        }
        else
        {
            has_inner_edge = true;
        }
    }
    if (n == 0)
    {
        return {};
    }
    ComplementBfsResult result{std::vector<int>(n, -1), std::vector<int>(n, -1), {}};
    result.distance[source] = 0;
    if (modulus != 0)
    {
        result.paths.resize(n);
        result.paths[source] = 1 % modulus;
    }

    // 距離1の頂点には始点から直接行く経路が1本だけある。
    std::vector<int> unseen, visited;
    visited.reserve(n);
    for (int v = 0; v < n; ++v)
    {
        if (v == source)
        {
            continue;
        }
        if (neighbor_of[v] == source)
        {
            unseen.push_back(v);
        }
        else
        {
            visited.push_back(v);
            result.parent[v] = source;
            result.distance[v] = 1;
            if (modulus != 0)
            {
                result.paths[v] = result.paths[source];
            }
        }
    }
    if (visited.empty() || unseen.empty())
    {
        return result;
    }

    // 始点に接続する辺しかなければ、残る頂点はすべて距離2。
    if (!has_inner_edge)
    {
        for (int v : unseen)
        {
            result.distance[v] = 2;
            result.parent[v] = visited.front();
            if (modulus != 0)
            {
                result.paths[v] = visited.size() % modulus;
            }
        }
        return result;
    }

    const auto size = static_cast<std::size_t>(n);
    const auto words = (size + 63) / 64;
    // 行列全体が辺数以下の語数に収まる場合だけビット列を使う。
    const bool dense = words <= edges.size() / size;
    std::vector<std::uint64_t> rows;
    std::vector<std::size_t> offset;
    std::vector<int> graph;
    if (dense)
    {
        rows.resize(size * words);
        for (const auto &[u, v] : edges)
        {
            const auto a = static_cast<unsigned>(u);
            const auto b = static_cast<unsigned>(v);
            rows[a * words + b / 64] |= std::uint64_t{1} << (b % 64);
            rows[b * words + a / 64] |= std::uint64_t{1} << (a % 64);
        }
    }
    else
    {
        offset.resize(size + 1);
        for (const auto &[u, v] : edges)
        {
            if (u != source && v != source)
            {
                ++offset[u];
                ++offset[v];
            }
        }
        std::partial_sum(offset.begin(), offset.end(), offset.begin());
        graph.resize(offset.back());
        for (const auto &[u, v] : edges)
        {
            if (u != source && v != source)
            {
                graph[--offset[u]] = v;
                graph[--offset[v]] = u;
            }
        }
    }
    const auto adjacent = [&](int u, unsigned v)
    {
        return (rows[u * words + v / 64] >> (v % 64)) & 1;
    };
    const auto first_layer = visited.size();
    for (std::size_t cursor = 0; cursor < visited.size() && !unseen.empty(); ++cursor)
    {
        const int u = visited[cursor];
        if (!dense)
        {
            for (auto i = offset[u]; i < offset[u + 1]; ++i)
            {
                neighbor_of[graph[i]] = u;
            }
        }
        std::size_t kept = 0;
        for (int v : unseen)
        {
            if (dense ? adjacent(u, v) : neighbor_of[v] == u)
            {
                unseen[kept++] = v;
            }
            else
            {
                result.distance[v] = result.distance[u] + 1;
                result.parent[v] = u;
                visited.push_back(v);
            }
        }
        unseen.resize(kept);
    }
    if (modulus <= 1 || first_layer == visited.size())
    {
        return result;
    }
    if (dense)
    {
        // 直前の層と補辺の共通部分だけを列挙する。距離1の経路数は一律1。
        std::vector<std::uint64_t> previous(words);
        std::size_t begin = 0;
        for (std::size_t i = first_layer; i < visited.size(); ++i)
        {
            const int u = visited[i];
            if (result.distance[u] != result.distance[visited[i - 1]])
            {
                std::fill(previous.begin(), previous.end(), 0);
                for (; begin < i; ++begin)
                {
                    const auto v = static_cast<unsigned>(visited[begin]);
                    previous[v / 64] |= std::uint64_t{1} << (v % 64);
                }
            }
            std::uint64_t count = 0;
            for (std::size_t j = 0; j < words; ++j)
            {
                auto parents = previous[j] & ~rows[u * words + j];
                if (result.distance[u] == 2)
                {
                    count += std::popcount(parents);
                    continue;
                }
                while (parents)
                {
                    const auto add = result.paths[j * 64 + std::countr_zero(parents)];
                    count = count >= modulus - add ? count - (modulus - add) : count + add;
                    parents &= parents - 1;
                }
            }
            result.paths[u] = count % modulus;
        }
        return result;
    }
    std::vector<std::uint64_t> layer_total(static_cast<std::size_t>(result.distance[visited.back()]) + 1);
    layer_total[1] = first_layer % modulus;
    std::fill(neighbor_of.begin(), neighbor_of.end(), -1);
    for (std::size_t cursor = first_layer; cursor < visited.size(); ++cursor)
    {
        const int u = visited[cursor];
        const int layer = result.distance[u];
        auto count = layer_total[layer - 1];
        for (auto i = offset[u]; i < offset[u + 1]; ++i)
        {
            const int v = graph[i];
            if (result.distance[v] == layer - 1 && neighbor_of[v] != u)
            {
                neighbor_of[v] = u;
                // 直前の層のうち、補グラフで辺のない頂点の経路数を引く。
                const auto invalid = result.paths[v];
                count = count >= invalid ? count - invalid : modulus - (invalid - count);
            }
        }
        result.paths[u] = count;
        auto &total = layer_total[layer];
        total = total >= modulus - count ? total - (modulus - count) : total + count;
    }
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
