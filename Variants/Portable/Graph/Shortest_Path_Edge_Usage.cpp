// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Shortest_Path_Edge_Usage.cpp
// 参考（距離順の分割）: https://atcoder.jp/contests/abc375/editorial/11133
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/shortest_path_edge_usage.md
//
// API一覧
// [shortest_path_edge_usage]
// shortest_path_edge_usage(n, edges, source, target, undirected=false):
//   最短距離と、各辺を使う最短路が none / some / all のどれかを返す。
//   頂点は0始まり。辺の長さは正のuint64_t。最短距離をuint64_tで表せなければnullopt。
//   到達不能なら距離はnullopt。距離がnulloptか始点と終点が同じなら全辺none。
//   通常版は頂点が範囲外ならout_of_range、重み0ならinvalid_argument。SKIP_RUNTIME_CHECKSで両検査を省略。
//   nは頂点数、mは辺数。時間O((n+m)log(n+m+1))、領域O(n+m)。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <queue>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SHORTEST_PATH_DISTANCE_DEFINED
#define SIRKIT_SHORTEST_PATH_DISTANCE_DEFINED

struct ShortestPathEdge
{
    int from;
    int to;
    std::uint64_t weight;
};

namespace detail
{
using ShortestPathAdjacency = std::vector<std::vector<std::pair<std::uint64_t, int>>>;

inline std::vector<std::optional<std::uint64_t>> shortest_path_edge_distances(const ShortestPathAdjacency &graph, int source)
{
    using State = std::pair<std::uint64_t, int>;
    std::priority_queue<State, std::vector<State>, std::greater<State>> pending;
    std::vector<std::optional<std::uint64_t>> distance(graph.size());
    distance[source] = 0;
    pending.emplace(0, source);
    while (!pending.empty())
    {
        const auto [prefix, vertex] = pending.top();
        pending.pop();
        if (prefix != distance[vertex].value())
        {
            continue;
        }
        for (const auto &[weight, next] : graph[vertex])
        {
            if (weight > std::numeric_limits<std::uint64_t>::max() - prefix)
            {
                continue;
            }
            const std::uint64_t candidate = prefix + weight;
            if (!distance[next] || candidate < distance[next].value())
            {
                distance[next] = candidate;
                pending.emplace(candidate, next);
            }
        }
    }
    return distance;
}
} // namespace detail

#endif

#ifndef SIRKIT_SHORTEST_PATH_EDGE_USAGE_DEFINED
#define SIRKIT_SHORTEST_PATH_EDGE_USAGE_DEFINED

enum class ShortestPathEdgeUse : std::uint8_t
{
    none,
    some,
    all,
};

struct ShortestPathEdgeUsage
{
    std::optional<std::uint64_t> distance;
    std::vector<ShortestPathEdgeUse> edge_use;
};

inline ShortestPathEdgeUsage shortest_path_edge_usage(
    int n, std::span<const ShortestPathEdge> edges, int source, int target, bool undirected = false)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (source < 0 || source >= n || target < 0 || target >= n)
    {
        throw std::out_of_range("shortest_path_edge_usage terminal");
    }
#endif
    const auto size = static_cast<std::size_t>(n);
    std::vector<std::size_t> offset(size + 1);
    for (const auto &[from, to, weight] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (from < 0 || from >= n || to < 0 || to >= n)
        {
            throw std::out_of_range("shortest_path_edge_usage endpoint");
        }
        if (weight == 0)
        {
            throw std::invalid_argument("shortest_path_edge_usage weight must be positive");
        }
#endif
        ++offset[from];
        if (undirected)
        {
            ++offset[to];
        }
    }
    using Use = ShortestPathEdgeUse;
    ShortestPathEdgeUsage result{std::nullopt, std::vector<Use>(edges.size())};
    if (source == target)
    {
        result.distance = 0;
        return result;
    }
    if (offset[source] == 0)
    {
        return result;
    }
    // 各頂点の出辺の番号を1本の配列にまとめる。累積した終端を挿入位置に使う。
    for (std::size_t v = 1; v <= size; ++v)
    {
        offset[v] += offset[v - 1];
    }
    std::vector<std::size_t> adjacent(offset.back());
    for (std::size_t i = edges.size(); i != 0;)
    {
        const auto &edge = edges[--i];
        adjacent[--offset[edge.from]] = i;
        if (undirected)
        {
            adjacent[--offset[edge.to]] = i;
        }
    }

    // 始点からの最短距離と、その距離を達成する直前の辺の本数。
    // 最大値ちょうどの最短路もあるので、終点の未到達は本数0で区別する。
    struct Label
    {
        std::uint64_t distance = std::numeric_limits<std::uint64_t>::max();
        std::size_t incoming = 0;
    };
    std::vector<Label> labels(size);
    labels[source].distance = 0;
    std::vector<int> order;
    order.reserve(size);
    using State = std::pair<std::uint64_t, int>;
    auto farther = [](const State &a, const State &b)
    {
        return a.first > b.first;
    };
    std::priority_queue<State, std::vector<State>, decltype(farther)> pending;
    pending.push({0, source});
    while (!pending.empty())
    {
        const auto [dist, u] = pending.top();
        pending.pop();
        if (dist != labels[u].distance)
        {
            continue;
        }
        // 終点から先には進まない。終点と同距離の頂点も中継点にはならない。
        if (dist >= labels[target].distance)
        {
            break;
        }
        order.push_back(u);
        for (auto j = offset[u]; j < offset[u + 1]; ++j)
        {
            const auto &[from, to, weight] = edges[adjacent[j]];
            if (weight > std::numeric_limits<std::uint64_t>::max() - dist)
            {
                continue;
            }
            const auto candidate = dist + weight;
            // u と一致する端点が打ち消され、反対側の頂点番号が残る。
            const int v = u ^ from ^ to;
            auto &label = labels[v];
            if (candidate < label.distance)
            {
                label = {candidate, 1};
                // 終点自身の更新後は等号が成り立つので、キューに入らない。
                if (candidate < labels[target].distance)
                {
                    pending.push({candidate, v});
                }
            }
            else if (candidate == label.distance)
            {
                ++label.incoming;
            }
        }
    }
    if (labels[target].incoming == 0)
    {
        return result;
    }

    result.distance = labels[target].distance;

    // 正重みなので最短路の頂点は確定順に並ぶ。逆順に終点へ続く辺を選ぶ。
    // crossing は未処理側から処理済み側へ向かう最短路上の辺の本数。
    std::vector<unsigned char> reaches_target(size);
    reaches_target[target] = 1;
    std::size_t crossing = labels[target].incoming;
    for (auto it = order.rbegin(); it != order.rend(); ++it)
    {
        const int u = *it;
        const auto dist = labels[u].distance;
        std::size_t outgoing = 0;
        for (auto j = offset[u]; j < offset[u + 1]; ++j)
        {
            const auto id = adjacent[j];
            const auto &[from, to, weight] = edges[id];
            const int v = u ^ from ^ to;
            if (reaches_target[v] && labels[v].distance - dist == weight)
            {
                result.edge_use[id] = crossing == 1 ? Use::all : Use::some;
                ++outgoing;
            }
        }
        if (outgoing)
        {
            reaches_target[u] = 1;
            // u を処理済みに移すと、出辺の代わりに入辺が境界をまたぐ。
            crossing = crossing - outgoing + labels[u].incoming;
        }
    }
    return result;
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
