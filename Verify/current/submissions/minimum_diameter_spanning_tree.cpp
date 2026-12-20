#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 9144b3adf096184937ff3dfab3270017502561b4ebdeee5b2c2817a9524b5fcb
// Verify: https://judge.yosupo.jp/problem/minimum_diameter_spanning_tree
// Submission: https://judge.yosupo.jp/submission/425824

// Library: Graph/Minimum_Diameter_Spanning_Tree.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（絶対中心と最小直径全域木）: https://doi.org/10.1016/0020-0190(94)00183-Y
// 参考（遠点を順次追加する打ち切りの着想）: https://judge.yosupo.jp/submission/403005
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/minimum_diameter_spanning_tree.md
//
// API一覧
// MinimumDiameterTreeEdge: 無向辺{from,to,weight}。頂点は[0,n)、重みは非負のint64_t。
// minimum_diameter_spanning_tree(n,edges): 最小直径全域木を{diameter,edge_ids}で返す。
// edge_idsは選んだ辺の入力添字。多重辺・重み0を扱い、自己辺は無視する。
// 空または非連結ならnullopt、1頂点では直径0、最適直径がint64_tの範囲外ならoverflow_error。
// 葉を除いた核がk頂点r辺なら、固定64ビットでO(n+m+k(k+r))時間・O(n+m+k²)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_MINIMUM_DIAMETER_SPANNING_TREE_DEFINED
#define SIRKIT_MINIMUM_DIAMETER_SPANNING_TREE_DEFINED

struct MinimumDiameterTreeEdge
{
    int from;
    int to;
    std::int64_t weight;
};

struct MinimumDiameterTreeResult
{
    std::int64_t diameter;
    std::vector<std::size_t> edge_ids;
};

namespace detail
{
using DiameterCost = std::uint64_t;
inline constexpr DiameterCost kDiameterOverflow = DiameterCost{1} << 63;
inline constexpr std::size_t kDiameterNoEdge = std::numeric_limits<std::size_t>::max();

inline DiameterCost capped_diameter_add(DiameterCost a, DiameterCost b)
{
    return a >= kDiameterOverflow || b >= kDiameterOverflow - a ? kDiameterOverflow : a + b;
}

struct DiameterArc
{
    int to;
    std::size_t edge_id;
};

using DiameterGraph = std::vector<std::vector<DiameterArc>>;
using DiameterEdges = std::span<const MinimumDiameterTreeEdge>;

// 取り出した最小値との最上位の相違ビットで分類する単調基数ヒープ。
class DiameterQueue
{
    using Item = std::pair<DiameterCost, int>;
    std::array<std::vector<Item>, 65> buckets_;
    DiameterCost last_ = 0;
    std::size_t count_ = 0;

public:
    void push(DiameterCost cost, int vertex)
    {
        buckets_[std::bit_width(cost ^ last_)].emplace_back(cost, vertex);
        ++count_;
    }

    bool empty() const
    {
        return count_ == 0;
    }

    Item pop()
    {
        if (buckets_[0].empty())
        {
            std::size_t i = 1;
            while (buckets_[i].empty())
            {
                ++i;
            }
            auto &items = buckets_[i];
            last_ = std::min_element(items.begin(), items.end())->first;
            for (const auto &[cost, v] : items)
            {
                buckets_[std::bit_width(cost ^ last_)].emplace_back(cost, v);
            }
            items.clear();
        }
        const auto item = buckets_[0].back();
        buckets_[0].pop_back();
        --count_;
        return item;
    }
};

struct DiameterRow
{
    std::vector<DiameterCost> distance;
    std::vector<int> order;
};

struct DiameterCenter
{
    DiameterCost diameter = kDiameterOverflow;
    int u = -1, v = -1;
    std::size_t id = kDiameterNoEdge;
    DiameterCost offset = 0;
};

class DiameterSearch
{
    const DiameterGraph &graph_;
    DiameterEdges edges_;
    const std::vector<DiameterCost> &height_;
    int n_;
    DiameterCost unit_;
    std::vector<DiameterRow> rows_;

    const DiameterRow &row(int source)
    {
        auto &[dist, order] = rows_[source];
        if (!dist.empty())
        {
            return rows_[source];
        }

        dist.assign(n_, kDiameterOverflow);
        order.reserve(n_);
        dist[source] = 0;
        if (unit_ != 0)
        {
            order.push_back(source);
            for (std::size_t i = 0; i < order.size(); ++i)
            {
                const auto u = order[i];
                const auto next = dist[u] + unit_;
                for (const auto &[v, id] : graph_[u])
                {
                    if (next < dist[v])
                    {
                        dist[v] = next;
                        order.push_back(v);
                    }
                }
            }
        }
        else
        {
            DiameterQueue queue;
            queue.push(0, source);
            while (!queue.empty())
            {
                const auto [d, v] = queue.pop();
                if (v < 0)
                {
                    order.push_back(~v);
                    continue;
                }
                if (d != dist[v])
                {
                    continue;
                }
                for (const auto &[to, id] : graph_[v])
                {
                    const auto next = d + edges_[id].weight;
                    if (next < dist[to])
                    {
                        dist[to] = next;
                        queue.push(next, to);
                    }
                }
                // 高さの分だけ先に仮想の葉を置き、葉までの距離順も同時に求める。
                if (height_[v] != 0)
                {
                    queue.push(d + height_[v], ~v);
                }
                else
                {
                    order.push_back(v);
                }
            }
        }
        if (static_cast<int>(order.size()) != n_ || dist[order.back()] + height_[order.back()] >= kDiameterOverflow)
        {
            throw std::overflow_error("minimum_diameter_spanning_tree: graph distance does not fit int64_t");
        }
        for (int v = 0; v < n_; ++v)
        {
            dist[v] += height_[v];
        }
        return rows_[source];
    }

    // u 側の距離の降順に、v 側の最大値が増える位置だけで両側の半径を等しくする。
    static void consider(DiameterCenter &best, int u, int v, std::size_t id, DiameterCost weight,
                         std::span<const DiameterCost> a, std::span<const DiameterCost> b, std::span<const int> order)
    {
        auto right = b[order.back()] + weight;
        for (auto i = order.size() - 1; i != 0 && right < best.diameter; --i)
        {
            const int x = order[i - 1];
            if (b[x] + weight > right)
            {
                if (a[x] < best.diameter - right)
                {
                    best = {a[x] + right, u, v, id, right - a[x]};
                }
                right = b[x] + weight;
            }
        }
    }

    // 中心から x に付いた木の先端までの距離の2倍。
    DiameterCost distance_twice(const DiameterCenter &center, int x)
    {
        const auto left = 2 * row(center.u).distance[x];
        if (center.u == center.v)
        {
            return left;
        }
        const auto right = 2 * row(center.v).distance[x];
        const auto remaining = 2 * static_cast<DiameterCost>(edges_[center.id].weight) - center.offset;
        return std::min(capped_diameter_add(left, center.offset), capped_diameter_add(right, remaining));
    }

    // 少数の頂点からの制約だけで求めた中心が全頂点を覆えば、その時点で最適性がわかる。
    DiameterCenter search(int witness)
    {
        int junctions = 0;
        for (const auto &arcs : graph_)
        {
            junctions += arcs.size() != 2;
        }
        // 分岐が少なければ、最初から全ての道を調べる方が安い。
        if (junctions < 12)
        {
            return complete();
        }
        constexpr int kLimit = 16;
        struct Constraints
        {
            std::array<DiameterCost, kLimit> cost;
            std::array<int, kLimit> order;
        };
        std::vector<Constraints> bound(n_);
        for (int i = 0; i < kLimit; ++i)
        {
            const auto &d = row(witness).distance;
            DiameterCenter best;
            for (int u = 0; u < n_; ++u)
            {
                auto &[cost, order] = bound[u];
                cost[i] = d[u] - height_[u] + height_[witness];
                int j = i;
                while (j > 0 && cost[order[j - 1]] > cost[i])
                {
                    order[j] = order[j - 1];
                    --j;
                }
                order[j] = i;
                const auto diameter = 2 * cost[order[i]];
                if (diameter < best.diameter)
                {
                    best = {diameter, u, u};
                }
            }
            for (int u = 0; u < n_; ++u)
            {
                const auto &[cost, order] = bound[u];
                // 辺の内部で改善するなら中心と u の距離も半径未満。三角不等式で除外できる。
                if (cost[order[i]] >= best.diameter)
                {
                    continue;
                }
                for (const auto &[v, id] : graph_[u])
                {
                    if (v > u)
                    {
                        consider(best, u, v, id, edges_[id].weight, cost, bound[v].cost, {order.data(), static_cast<std::size_t>(i + 1)});
                    }
                }
            }
            if (best.diameter == kDiameterOverflow)
            {
                return best;
            }
            auto radius = best.diameter;
            witness = -1;
            for (int x = 0; x < n_; ++x)
            {
                const auto cost = distance_twice(best, x);
                if (cost > radius)
                {
                    radius = cost;
                    witness = x;
                }
            }
            if (witness == -1)
            {
                return best;
            }
        }
        return complete();
    }

    // 次数2の頂点が続く道を一括で扱う。長さ L が int64_t の上限を超える前に分割する。
    DiameterCenter complete()
    {
        std::vector<char> terminal(n_);
        for (int u = 0; u < n_; ++u)
        {
            terminal[u] = graph_[u].size() != 2;
        }
        // 閉路だけのときにも切れ目を1つ置く。
        terminal[0] = true;
        for (int u = 0; u < n_; ++u)
        {
            if (u != 0 && graph_[u].size() == 2)
            {
                continue;
            }
            for (auto arc : graph_[u])
            {
                DiameterCost length = 0;
                int v = u;
                do
                {
                    const auto weight = static_cast<DiameterCost>(edges_[arc.edge_id].weight);
                    if (length + weight >= kDiameterOverflow)
                    {
                        terminal[v] = true;
                        length = 0;
                    }
                    length += weight;
                    const auto next = arc.to;
                    arc = graph_[next][graph_[next][0].to == v];
                    v = next;
                } while (!terminal[v]);
            }
        }
        DiameterCenter best;
        for (int u = 0; u < n_; ++u)
        {
            if (terminal[u])
            {
                const auto &[cost, order] = row(u);
                const auto diameter = 2 * cost[order.back()];
                if (diameter < best.diameter)
                {
                    best = {diameter, u, u};
                }
            }
        }
        std::vector<DiameterArc> path;
        std::vector<DiameterCost> position(n_, kDiameterOverflow);
        std::vector<std::pair<DiameterCost, DiameterCost>> internal;
        for (int u = 0; u < n_; ++u)
        {
            if (!terminal[u])
            {
                continue;
            }
            const auto &[cost, order] = rows_[u];
            for (auto first : graph_[u])
            {
                if (terminal[first.to])
                {
                    if (first.to > u && static_cast<DiameterCost>(edges_[first.edge_id].weight) == cost[first.to] - height_[first.to])
                    {
                        consider(best, u, first.to, first.edge_id, edges_[first.edge_id].weight, cost, rows_[first.to].distance, order);
                    }
                    continue;
                }
                path.clear();
                int v = u;
                auto arc = first;
                DiameterCost length = 0;
                do
                {
                    path.push_back(arc);
                    length += edges_[arc.edge_id].weight;
                    const auto next = arc.to;
                    arc = graph_[next][graph_[next][0].to == v];
                    v = next;
                } while (!terminal[v]);
                if (v < u || (v == u && path.front().edge_id > path.back().edge_id))
                {
                    continue;
                }
                // 各制約を min(t + A, B - t) と表す。負の A もあるので A+L を保存する。
                const auto &to = rows_[v].distance;
                DiameterCost prefix = 0;
                DiameterQueue queue;
                // 内部の点 x では、両端からの経路に加えて t から直接進む経路がある。
                // 折れ線を2本に分け、A = 高さ - 位置 の分だけ別に整列しておく。
                for (std::size_t i = 0; i + 1 < path.size(); ++i)
                {
                    const auto [x, id] = path[i];
                    prefix += edges_[id].weight;
                    position[x] = prefix;
                    queue.push(length - prefix + height_[x], x);
                }
                internal.clear();
                while (!queue.empty())
                {
                    const auto [left, x] = queue.pop();
                    internal.emplace_back(left, length + to[x]);
                }
                DiameterCost right = 0, candidate = best.diameter, offset = 0;
                const auto scan = [&](DiameterCost left, DiameterCost b)
                {
                    if (b > right)
                    {
                        // left < L になる前に、終点の制約から right >= L が保証される。
                        const auto diameter = left >= length ? capped_diameter_add(left - length, right)
                                                             : capped_diameter_add(right - length, left);
                        if (right != 0 && diameter < candidate)
                        {
                            candidate = diameter;
                            offset = left >= length ? right - (left - length) : right + (length - left);
                        }
                        right = b;
                    }
                };
                for (auto it = order.rbegin(); it != order.rend(); ++it)
                {
                    const int x = *it;
                    const auto left = length + cost[x];
                    while (!internal.empty() && internal.back().first > left)
                    {
                        scan(internal.back().first, internal.back().second);
                        internal.pop_back();
                    }
                    scan(left, position[x] == kDiameterOverflow ? length + to[x] : position[x] + height_[x]);
                }
                while (!internal.empty())
                {
                    scan(internal.back().first, internal.back().second);
                    internal.pop_back();
                }
                int previous = u;
                for (const auto &[x, id] : path)
                {
                    position[x] = kDiameterOverflow;
                    const auto width = 2 * static_cast<DiameterCost>(edges_[id].weight);
                    if (candidate < best.diameter && offset <= width)
                    {
                        best = offset == width ? DiameterCenter{candidate, x, x}
                                               : DiameterCenter{candidate, previous, x, id, offset};
                    }
                    offset -= std::min(offset, width);
                    previous = x;
                }
            }
        }
        return best;
    }

public:
    DiameterSearch(const DiameterGraph &graph, DiameterEdges edges, const std::vector<DiameterCost> &height)
        : graph_(graph), edges_(edges), height_(height), n_(static_cast<int>(graph.size())), unit_(edges[graph[0][0].edge_id].weight), rows_(n_)
    {
        for (int u = 0; u < n_; ++u)
        {
            if (height[u] != 0)
            {
                unit_ = 0;
            }
            for (const auto &[v, id] : graph[u])
            {
                if (static_cast<DiameterCost>(edges[id].weight) != unit_)
                {
                    unit_ = 0;
                }
            }
        }
    }

    DiameterCost run(std::vector<std::size_t> &selected)
    {
        const auto tallest = static_cast<int>(std::max_element(height_.begin(), height_.end()) - height_.begin());
        const auto &first = row(tallest);
        DiameterCost other = 0;
        for (int v = 0; v < n_; ++v)
        {
            if (v != tallest)
            {
                other = std::max(other, first.distance[v]);
            }
        }
        // 最も高い木の先端が遠すぎると中心はその木の中に入る。根からの最短路木で下界を達成する。
        const auto best = height_[tallest] >= other
                              ? DiameterCenter{capped_diameter_add(height_[tallest], other), tallest, tallest}
                              : search(first.order.back());
        if (best.diameter == kDiameterOverflow)
        {
            return kDiameterOverflow;
        }

        std::vector<DiameterCost> label(n_);
        for (int x = 0; x < n_; ++x)
        {
            label[x] = distance_twice(best, x) - 2 * height_[x];
        }
        // 中心からの距離が辺の長さだけ増える向きにたどる。長さ0の閉路は訪問済み印で避ける。
        std::vector<char> seen(n_);
        std::vector<int> queue{best.u};
        seen[best.u] = true;
        if (best.u != best.v)
        {
            selected.push_back(best.id);
            seen[best.v] = true;
            queue.push_back(best.v);
        }
        for (std::size_t i = 0; i < queue.size(); ++i)
        {
            const int u = queue[i];
            for (const auto &[v, id] : graph_[u])
            {
                if (!seen[v] && label[v] >= label[u] && label[v] - label[u] == 2 * static_cast<DiameterCost>(edges_[id].weight))
                {
                    seen[v] = true;
                    queue.push_back(v);
                    selected.push_back(id);
                }
            }
        }
        return best.diameter;
    }
};
} // namespace detail

inline std::optional<MinimumDiameterTreeResult> minimum_diameter_spanning_tree(
    int n, std::span<const MinimumDiameterTreeEdge> edges)
{
    if (n < 0)
    {
        throw std::length_error("minimum_diameter_spanning_tree: negative vertex count");
    }
    if (n == 0)
    {
        return std::nullopt;
    }
    const auto count = static_cast<std::size_t>(n);
    using Cost = detail::DiameterCost;
    constexpr auto kMaxCells = static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) / sizeof(Cost);
    if (count > kMaxCells / count)
    {
        throw std::length_error("minimum_diameter_spanning_tree: distance matrix too large");
    }

    std::vector<std::vector<detail::DiameterArc>> graph(count);
    for (std::size_t id = 0; id < edges.size(); ++id)
    {
        const auto &[from, to, weight] = edges[id];
#ifndef SKIP_RUNTIME_CHECKS
        if (from < 0 || from >= n || to < 0 || to >= n)
        {
            throw std::out_of_range("minimum_diameter_spanning_tree: edge endpoint out of range");
        }
        if (weight < 0)
        {
            throw std::invalid_argument("minimum_diameter_spanning_tree: negative edge weight");
        }
#endif
        if (from != to)
        {
            graph[std::min(from, to)].push_back({std::max(from, to), id});
        }
    }
    // 小さい方の端点でまとめ、各頂点対について最軽量の入力辺を1本だけ残す。
    std::vector<int> mark(n, -1);
    for (int u = 0; u < n; ++u)
    {
        auto &arcs = graph[u];
        int size = 0;
        for (const auto [v, id] : arcs)
        {
            if (mark[v] == -1)
            {
                mark[v] = size;
                arcs[size++] = {v, id};
            }
            else if (edges[id].weight < edges[arcs[mark[v]].edge_id].weight)
            {
                arcs[mark[v]].edge_id = id;
            }
        }
        arcs.resize(size);
        for (const auto &[v, id] : arcs)
        {
            mark[v] = -1;
        }
    }
    for (int u = 0; u < n; ++u)
    {
        for (const auto &[v, id] : graph[u])
        {
            if (u < v)
            {
                graph[v].push_back({u, id});
            }
        }
    }
    // 別成分があれば、距離が表現範囲を超える成分があっても nullopt を優先する。
    std::vector<int> queue{0};
    mark[0] = 0;
    for (std::size_t i = 0; i < queue.size(); ++i)
    {
        for (const auto &[v, id] : graph[queue[i]])
        {
            if (mark[v] < 0)
            {
                mark[v] = 0;
                queue.push_back(v);
            }
        }
    }
    if (queue.size() < count)
    {
        return std::nullopt;
    }
    queue.clear();
    for (int u = 0; u < n; ++u)
    {
        mark[u] = static_cast<int>(graph[u].size());
        if (mark[u] == 1)
        {
            queue.push_back(u);
        }
    }
    std::vector<std::size_t> selected;
    selected.reserve(count - 1);
    // 葉に接続する辺は必須。縮めた木の高さと内部の最長距離を集計する。
    std::vector<Cost> height(n);
    Cost answer = 0;
    for (std::size_t i = 0; i < queue.size(); ++i)
    {
        const int u = queue[i];
        mark[u] = 0;
        for (const auto &[v, id] : graph[u])
        {
            if (mark[v] > 0)
            {
                selected.push_back(id);
                const auto h = detail::capped_diameter_add(height[u], edges[id].weight);
                answer = std::max(answer, detail::capped_diameter_add(height[v], h));
                height[v] = std::max(height[v], h);
                if (--mark[v] == 1)
                {
                    queue.push_back(v);
                }
            }
        }
    }
    if (selected.size() + 1 < count)
    {
        detail::DiameterGraph core;
        std::vector<Cost> reduced;

        for (int u = 0; u < n; ++u)
        {
            if (mark[u] > 0)
            {
                mark[u] = static_cast<int>(core.size());
                core.push_back(std::move(graph[u]));
                reduced.push_back(height[u]);
            }
            else
            {
                mark[u] = -1;
            }
        }
        for (auto &arcs : core)
        {
            int size = 0;
            for (const auto [v, id] : arcs)
            {
                if (mark[v] >= 0)
                {
                    arcs[size++] = {mark[v], id};
                }
            }
            arcs.resize(size);

        }
        const auto extra = detail::DiameterSearch(core, edges, reduced).run(selected);
        answer = std::max(answer, extra);
    }
    if (answer == detail::kDiameterOverflow)
    {
        throw std::overflow_error("minimum_diameter_spanning_tree: minimum diameter does not fit int64_t");
    }
    return MinimumDiameterTreeResult{static_cast<std::int64_t>(answer), std::move(selected)};
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify I/O: Verify/current/common/fast_io.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef SIRKIT_VERIFY_FAST_IO_DEFINED
#define SIRKIT_VERIFY_FAST_IO_DEFINED

// VerifyInput(file=stdin): 非所有のFILEから読む。別の入力方式と混用しない。
// >> 整数: 64bit以下の十進整数を読む。検査省略時は値域内の正しい入力を前提とする。
// >> char/string: 空白を飛ばし、1文字／空白までの文字列を読む。
// >> 浮動小数点: 十進文字列を変換する。通常のCロケールで使う。
// bool / !: 直前までの読み取りが成功しているか／失敗したかを返す。
class VerifyInput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<unsigned char, buffer_size + 1> buffer_;
    std::size_t position_ = 0, size_ = 0;
    bool good_ = true;

    int peek() {
        if (position_ == size_) {
            size_ = std::fread(buffer_.data(), 1, buffer_size, file_);
            buffer_[size_] = 0; // 補充後の末尾は常に数字でない番兵。
            position_ = 0;
            if (size_ == 0) return EOF;
        }
        return buffer_[position_];
    }

    int skip_space() {
        int c;
        while ((c = peek()) != EOF && c <= ' ') ++position_;
        if (c == EOF) good_ = false;
        return c;
    }

public:
    explicit VerifyInput(std::FILE* file = stdin) : file_(file) {}
    VerifyInput(const VerifyInput&) = delete;
    VerifyInput& operator=(const VerifyInput&) = delete;

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyInput& operator>>(T& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        bool negative = false;
        if (c == '-' || c == '+') {
            negative = c == '-';
            ++position_;
            c = peek();
        }
        if (c == EOF) {
            good_ = false;
            return *this;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (c < '0' || c > '9') {
            good_ = false;
            return *this;
        }
        // 先頭の0を除けば、20桁以下の末尾直前の値はuint64_tに収まる。
        while (c == '0') {
            ++position_;
            c = peek();
        }
        std::uint64_t previous = 0;
        unsigned last_digit = 0;
        std::size_t digits = 0;
#endif
        std::uint64_t value = 0;
#ifdef SKIP_RUNTIME_CHECKS
        // バッファ末尾の番兵で内側の範囲判定を省き、数字が境界をまたぐときだけ補充する。
        for (;;) {
            const unsigned char* first = buffer_.data() + position_;
            const unsigned char* cursor = first;
            while (static_cast<unsigned>(*cursor - '0') < 10) {
                value = value * 10 + static_cast<unsigned>(*cursor - '0');
                ++cursor;
            }
            position_ += static_cast<std::size_t>(cursor - first);
            if (position_ != size_) break;
            c = peek();
            if (c == EOF) break;
        }
#else
        while (c >= '0' && c <= '9') {
            previous = value;
            last_digit = static_cast<unsigned>(c - '0');
            if (digits <= 20) ++digits;
            value = value * 10 + static_cast<unsigned>(c - '0');
            ++position_;
            c = peek();
        }
#endif
#ifndef SKIP_RUNTIME_CHECKS
        constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
        if ((c != EOF && c > ' ') || digits > 20
            || (digits == 20 && (previous > maximum / 10
                || (previous == maximum / 10 && last_digit > maximum % 10)))) {
            good_ = false;
            return *this;
        }
        std::uint64_t limit = static_cast<std::uint64_t>(std::numeric_limits<T>::max());
        if constexpr (std::is_signed_v<T>) limit += negative;
        else if (negative && value != 0) good_ = false;
        if (value > limit) good_ = false;
        if (!good_) return *this;
#endif
        if constexpr (std::is_signed_v<T>) {
            constexpr std::uint64_t minimum_magnitude =
                static_cast<std::uint64_t>(std::numeric_limits<T>::max()) + 1;
            // -(最小値)は評価せず、絶対値が最大値+1のときだけ最小値を使う。
            result = negative
                ? (value == minimum_magnitude ? std::numeric_limits<T>::min()
                                  : static_cast<T>(-static_cast<T>(value)))
                : static_cast<T>(value);
        } else result = static_cast<T>(value);
        return *this;
    }

    VerifyInput& operator>>(char& result) {
        if (!good_) return *this;
        const int c = skip_space();
        if (c != EOF) {
            result = static_cast<char>(c);
            ++position_;
        }
        return *this;
    }

    VerifyInput& operator>>(std::string& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        result.clear();
        for (;;) {
            const std::size_t first = position_;
            while (position_ < size_ && buffer_[position_] > ' ') ++position_;
            result.append(reinterpret_cast<const char*>(buffer_.data() + first), position_ - first);
            if (position_ != size_ || peek() == EOF) break;
        }
        return *this;
    }

    template<class T> requires std::is_floating_point_v<T>
    VerifyInput& operator>>(T& result) {
        std::string token;
        *this >> token;
        if (!good_) return *this;
#ifndef SKIP_RUNTIME_CHECKS
        char* end = nullptr;
        const long double value = std::strtold(token.c_str(), &end);
        if (end != token.c_str() + token.size()) good_ = false;
        else result = static_cast<T>(value);
#else
        result = static_cast<T>(std::strtold(token.c_str(), nullptr));
#endif
        return *this;
    }
};

// VerifyOutput(file=stdout): 非所有のFILEへ書く。破棄時にflushし、FILEは閉じない。
// << 整数/char/文字列/浮動小数点: 値を出力する。整数は64bit以下に対応する。
// fixed(digits): 浮動小数点を小数点以下digits桁で出力する（digits>=0）。
// flush(): バッファの内容をFILEへ渡す。bool / !で書き込み失敗を確認できる。
class VerifyOutput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<char, buffer_size> buffer_;
    std::size_t size_ = 0;
    int precision_ = 6;
    bool fixed_ = false, good_ = true;

    void write(std::string_view text) {
        while (!text.empty() && good_) {
            if (size_ == buffer_.size()) flush();
            const auto count = std::min(text.size(), buffer_.size() - size_);
            std::memcpy(buffer_.data() + size_, text.data(), count);
            size_ += count;
            text.remove_prefix(count);
        }
    }

public:
    explicit VerifyOutput(std::FILE* file = stdout) : file_(file) {}
    VerifyOutput(const VerifyOutput&) = delete;
    VerifyOutput& operator=(const VerifyOutput&) = delete;
    ~VerifyOutput() { flush(); }

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    VerifyOutput& fixed(int digits) {
        if (digits < 0) throw std::invalid_argument("negative output precision");
        fixed_ = true;
        precision_ = digits;
        return *this;
    }

    void flush() noexcept {
        std::size_t written = 0;
        while (written < size_ && good_) {
            const auto count = std::fwrite(buffer_.data() + written, 1, size_ - written, file_);
            if (count == 0) good_ = false;
            written += count;
        }
        size_ = 0;
    }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyOutput& operator<<(T value) {
        if constexpr (std::is_same_v<T, bool>) return *this << static_cast<char>('0' + value);
        else {
            constexpr std::size_t capacity = std::numeric_limits<std::uint64_t>::digits10 + 3;
            if (buffer_.size() - size_ < capacity) flush();
            if (!good_) return *this;
            const auto end = std::to_chars(buffer_.data() + size_, buffer_.data() + size_ + capacity, value).ptr;
            size_ = static_cast<std::size_t>(end - buffer_.data());
            return *this;
        }
    }

    VerifyOutput& operator<<(char value) {
        if (size_ == buffer_.size()) flush();
        if (good_) buffer_[size_++] = value;
        return *this;
    }

    VerifyOutput& operator<<(std::string_view value) { write(value); return *this; }
    VerifyOutput& operator<<(const std::string& value) { write(value); return *this; }
    VerifyOutput& operator<<(const char* value) { write(value); return *this; }

    template<class T> requires std::is_floating_point_v<T>
    VerifyOutput& operator<<(T value) {
        char local[128];
        const char* format = fixed_ ? "%.*Lf" : "%.*Lg";
        const int count = std::snprintf(local, sizeof(local), format, precision_,
                                        static_cast<long double>(value));
        if (count < 0) good_ = false;
        else if (static_cast<std::size_t>(count) < sizeof(local))
            write(std::string_view(local, static_cast<std::size_t>(count)));
        else {
            std::vector<char> text(static_cast<std::size_t>(count) + 1);
            std::snprintf(text.data(), text.size(), format, precision_, static_cast<long double>(value));
            write(std::string_view(text.data(), static_cast<std::size_t>(count)));
        }
        return *this;
    }
};

inline VerifyInput verify_in;
inline VerifyOutput verify_out;
#endif


#include <cstddef>
#include <vector>

int main()
{
    int n, m;
    verify_in >> n >> m;
    std::vector<MinimumDiameterTreeEdge> edges(m);
    for (auto &[from, to, weight] : edges)
    {
        verify_in >> from >> to >> weight;
    }
    const auto result = minimum_diameter_spanning_tree(n, edges);
    verify_out << result->diameter << '\n';
    for (std::size_t i = 0; i < result->edge_ids.size(); ++i)
    {
        if (i != 0)
        {
            verify_out << ' ';
        }
        verify_out << result->edge_ids[i];
    }
    verify_out << '\n';
}
