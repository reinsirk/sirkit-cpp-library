#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: aefc685ad40054d29c860cad7a86a5d2de819877695984528153a7de0f3c1270
// Verify: https://judge.yosupo.jp/problem/vertex_add_range_contour_sum_on_tree
// Submission: https://judge.yosupo.jp/submission/425828

// Library: Graph/Tree_Contour.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（Fenwick Tree）: https://doi.org/10.1002/spe.4380240306
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/tree_contour.md
//
// API一覧
// VertexAddContourSum / ContourAddVertexGet: std::vectorを渡して要素型を推論できる。
// TreeContourIndex(n, edges): 辺{u,v}の長さを1とする無向木を前処理する。
// TreeContourIndex::weighted(n, edges): TreeContourEdge{from,to,length}の非負int64_t長を用いる。
// 前処理はO(1+n log(n+1))時間・領域。size()は頂点数をO(1)で返す。
// VertexAddContourSum<T>(index,initial={}): 値の初期化、add(v,delta): 点に加算、sum(v,l,r): 距離[l,r)の和。
// ContourAddVertexGet<T>(index,initial={}): 値の初期化、add_range(v,l,r,delta): 距離[l,r)に加算、get(v): 点の値。
// 初期値を省略すると全頂点0。構築は両型O(1+n log(n+1))。以後は各操作O(log²(n+1))。
// 頂点は[0,n)、空木可。負の距離境界・空区間可。距離INT64_MAX以上は半開のint64_t区間には含まれない。
// Tは加法が可換で、T{}は単位元。+=と-=が使えること。加減算は非送出とし、途中の値もTで表現可能なこと。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TREE_CONTOUR_DEFINED
#define SIRKIT_TREE_CONTOUR_DEFINED

struct TreeContourEdge
{
    int from;
    int to;
    std::int64_t length;
};

namespace detail
{
using ContourDistance = std::int64_t;

struct ContourStep
{
    int all;
    int branch;
    int all_position;
    int branch_position;
};

struct ContourBucket
{
    std::size_t size = 0, offset = 0;
};

// 道の両端で距離が飽和しても、その差は小さくなり得る。
// high * 2^32 + low で表す。辺長の加算が最大 2^30 回なので high は int64_t に収まる。
struct ContourPosition
{
    std::int64_t high = 0;
    std::uint32_t low = 0;

    ContourPosition shift(ContourDistance delta) const
    {
        const auto sum = static_cast<std::int64_t>(low) + static_cast<std::uint32_t>(delta);
        return {high + (delta >> 32) + (sum >> 32), static_cast<std::uint32_t>(sum)};
    }

    auto operator<=>(const ContourPosition &) const = default;
};

struct ContourLayout
{
    struct Path
    {
        std::size_t begin;
        int count;
    };
    struct Weighted
    {
        std::unique_ptr<ContourDistance[]> distances;
        std::vector<ContourPosition> positions;
    };

    // branch は枝の表番号。重心自身は -1、道の上の頂点は kLine。
    static constexpr int kLine = -2;
    std::vector<Path> paths;
    std::vector<ContourStep> steps;
    std::vector<ContourBucket> buckets;
    std::unique_ptr<Weighted> weighted;
    ContourDistance scale = 1;
    int bound = 1;
    std::size_t cells = 0;

    std::span<const ContourStep> path(std::size_t v) const
    {
        return {steps.data() + paths[v].begin, static_cast<std::size_t>(paths[v].count)};
    }

    // 道の上で left <= |x| < right を満たす整数 x の区間。距離 0 は一度だけ数える。
    template <class Int, class Apply>
    static void line_ranges(Int left, Int right, Apply apply)
    {
        if (left == 0)
        {
            apply(1 - right, right);
        }
        else
        {
            apply(1 - right, 1 - left);
            apply(left, right);
        }
    }

    template <class Visit>
    void weighted_ranges(int v, ContourDistance left, ContourDistance right, Visit visit) const
    {
        const auto &distances = weighted->distances;
        const auto &positions = weighted->positions;
        const auto apply = [&](int id, ContourDistance a, ContourDistance b, bool branch)
        {
            const auto list = std::span<const ContourDistance>(distances.get() + buckets[id].offset, buckets[id].size);
            const auto first = std::lower_bound(list.begin(), list.end(), a);
            const auto last = std::lower_bound(first, list.end(), b);
            if (first != last)
            {
                visit(buckets[id], first - list.begin(), last - list.begin(), branch);
            }
        };
        for (const auto &step : path(v))
        {
            if (step.branch == kLine)
            {
                const auto &bucket = buckets[step.all];
                const auto first = positions.begin() + step.branch_position;
                const auto last = first + bucket.size;
                const auto center = first[step.all_position];
                const auto rank = [&](ContourDistance delta)
                {
                    return std::lower_bound(first, last, center.shift(delta)) - first;
                };
                const auto interval = [&](ContourDistance lo, ContourDistance hi)
                {
                    const auto a = rank(lo), b = rank(hi);
                    if (a < b)
                    {
                        visit(bucket, a, b, false);
                    }
                };
                line_ranges(left, right, interval);
                continue;
            }
            const auto d = distances[buckets[step.all].offset + step.all_position];
            if (d >= right)
            {
                continue;
            }
            apply(step.all, left - d, right - d, false);
            if (step.branch >= 0)
            {
                apply(step.branch, left - d, right - d, true);
            }
        }
    }

    template <class Visit>
    void ranges(int v, ContourDistance left, ContourDistance right, Visit visit) const
    {
        if (left >= right || right <= 0)
        {
            return;
        }
        left = std::max<ContourDistance>(0, left);
        if (weighted)
        {
            weighted_ranges(v, left, right, visit);
            return;
        }
        // 全辺の長さが等しければ、端点だけを辺数に換算して扱える。
        const auto scaled = [&](ContourDistance x)
        {
            if (x == 0)
            {
                return ContourDistance{};
            }
            if (scale == 0)
            {
                return static_cast<ContourDistance>(paths.size());
            }
            return (x - 1) / scale + 1;
        };
        if (scale != 1)
        {
            left = scaled(left);
            right = scaled(right);
            if (left == right)
            {
                return;
            }
        }
        if (left >= bound)
        {
            return;
        }
        if (left == 0 && right >= bound)
        {
            visit(buckets.front(), 0, buckets.front().size, false);
            return;
        }
        const auto lo = static_cast<int>(left);
        const auto hi = static_cast<int>(std::min<ContourDistance>(right, paths.size()));

        const auto apply = [&](int id, int a, int b, bool branch)
        {
            const auto &bucket = buckets[id];
            const int r = std::min(b, static_cast<int>(bucket.size));
            if (a < r)
            {
                visit(bucket, a, r, branch);
            }
        };
        for (const auto &step : path(v))
        {
            const auto d = step.all_position;
            // この成分の頂点までの距離は、重心（道では端点）を経由した距離以下。
            const auto limit = d + static_cast<int>(buckets[step.all].size);
            if (lo >= limit)
            {
                break;
            }
            if (lo == 0 && limit <= hi)
            {
                visit(buckets[step.all], 0, buckets[step.all].size, false);
                break;
            }
            if (step.branch == kLine)
            {
                line_ranges(lo, hi, [&](int a, int b)
                            {
                                apply(step.all, std::max(0, d + a), d + b, false);
                            });
            }
            else if (d < hi)
            {
                apply(step.all, std::max(0, lo - d), hi - d, false);
                if (step.branch >= 0)
                {
                    apply(step.branch, std::max(0, lo - d - 1), hi - d - 1, true);
                }
            }
        }
    }
};

struct ContourArc
{
    int to;
    ContourDistance length;
};

struct ContourGraph
{
    std::vector<int> offsets;
    std::vector<ContourArc> arcs;
    explicit ContourGraph(int n) : offsets(n + 1), arcs(2 * (n - 1))
    {
    }

    std::size_t size() const
    {
        return offsets.size() - 1;
    }
    std::span<const ContourArc> operator[](int v) const
    {
        return std::span<const ContourArc>(arcs).subspan(offsets[v], offsets[v + 1] - offsets[v]);
    }
};

inline TreeContourEdge contour_edge(const std::pair<int, int> &edge)
{
    return {edge.first, edge.second, 1};
}

inline TreeContourEdge contour_edge(TreeContourEdge edge)
{
    return edge;
}

inline ContourDistance contour_distance_add(ContourDistance a, ContourDistance b)
{
    constexpr auto kMaximum = std::numeric_limits<ContourDistance>::max();
    return a > kMaximum - b ? kMaximum : a + b;
}

class ContourLayoutBuilder
{
    struct Part
    {
        int root, depth, length;
    };
    struct Member
    {
        int vertex;
        int parent;
        ContourDistance distance;
    };
    std::vector<int> first_, order_;
    std::vector<ContourDistance> weights_;
    ContourLayout &layout_;
    std::vector<std::uint8_t> removed_;
    std::vector<int> parents_, sizes_, vertices_;
    std::vector<Part> parts_;
    std::vector<Member> members_, scratch_;
    std::size_t step_count_ = 0;
    std::vector<ContourDistance> last_;

    void assign_offsets(int all)
    {
        for (std::size_t i = all; i < layout_.buckets.size(); ++i)
        {
            auto &bucket = layout_.buckets[i];
            bucket.offset = layout_.cells;
            layout_.cells += bucket.size;
        }
    }

    void reserve_path(int v, int depth)
    {
        layout_.paths[v] = {step_count_, depth + 1};
        step_count_ += depth + 1;
    }

    // 分岐点（成分内の次数が 3 以上）の数を重みとする重心分解。

    // 分岐点がなければ成分は道。最後に取り出す頂点が端点になる。
    void decompose()
    {
        std::vector<std::pair<int, int>> pending{{0, 0}};
        while (!pending.empty())
        {
            const auto [root, depth] = pending.back();
            pending.pop_back();
            vertices_.clear();
            vertices_.push_back(root);
            int branches = 0;
            for (std::size_t i = 0; i < vertices_.size(); ++i)
            {
                const auto v = vertices_[i];

                int degree = v == root ? 0 : 1;
                for (int to = first_[v]; to < first_[v + 1]; ++to)
                {
                    if (!removed_[to])
                    {
                        vertices_.push_back(to);
                        ++degree;
                    }
                }
                sizes_[v] = (degree > 2);
                branches += sizes_[v];
            }
            const auto count = static_cast<int>(vertices_.size());
            if (branches == 0 && count > 1)
            {
                parts_.push_back({vertices_.back(), depth, count});
                for (const auto v : vertices_)
                {
                    reserve_path(v, depth);
                }
                continue;
            }
            auto centroid = root;
            for (int i = count - 1; i > 0; --i)
            {
                const auto v = vertices_[i];
                if (sizes_[v] >= (branches + 1) / 2)
                {
                    centroid = v;
                    break;
                }
                sizes_[parents_[v]] += sizes_[v];
            }
            parts_.push_back({centroid, depth, 0});
            removed_[centroid] = true;
            reserve_path(centroid, depth);
            if (centroid != root)
            {
                pending.emplace_back(root, depth + 1);
            }
            for (int to = first_[centroid]; to < first_[centroid + 1]; ++to)
            {
                if (!removed_[to])
                {
                    pending.emplace_back(to, depth + 1);
                }
            }
        }
    }

    // 距離は非負の固定幅整数。大きい成分の整列を高々 8 回の安定な分配で済ませる。
    void sort_members()
    {
        if (members_.size() <= 64)
        {
            std::sort(members_.begin(), members_.end(), [](auto a, auto b)
                      {
                          return a.distance < b.distance;
                      });
            return;
        }
        scratch_.resize(members_.size());
        std::uint64_t mask = 0;
        for (const auto &m : members_)
        {
            mask |= static_cast<std::uint64_t>(m.distance);
        }
        for (int shift = 0; mask != 0; shift += 8, mask >>= 8)
        {
            if ((mask & 255) == 0)
            {
                continue;
            }
            std::array<unsigned, 256> pos{};
            const auto digit = [&](const Member &m)
            {
                return (m.distance >> shift) & 255;
            };
            for (const auto &m : members_)
            {
                ++pos[digit(m)];
            }
            unsigned sum = 0;
            for (auto &p : pos)
            {
                auto old = p;
                p = sum;
                sum += old;
            }
            for (const auto &m : members_)
            {
                scratch_[pos[digit(m)]++] = m;
            }
            members_.swap(scratch_);
        }
    }

    // 距離順の列から一つの枝を抜き出しても整列済み。
    // 全体と各枝で同値をまとめ、双方の順位を同時に決める。
    void weighted_ranks(int all, int depth)
    {
        sort_members();
        last_.assign(layout_.buckets.size() - all, -1);
        last_[0] = 0;
        const auto rank = [&](int id, ContourDistance distance)
        {
            auto &prev = last_[id - all];
            auto &count = layout_.buckets[id].size;
            if (prev != distance)
            {
                ++count;
            }
            prev = distance;
            return static_cast<int>(count - 1);
        };
        for (const auto &[v, parent, d] : members_)
        {
            auto &step = layout_.steps[layout_.paths[v].begin + depth];
            step.all_position = rank(all, d);
            step.branch_position = rank(step.branch, d);
        }
        assign_offsets(all);
        auto &distances = layout_.weighted->distances;
        distances[layout_.buckets[all].offset] = 0;
        for (const auto &[v, parent, d] : members_)
        {
            const auto &step = layout_.steps[layout_.paths[v].begin + depth];
            distances[layout_.buckets[all].offset + step.all_position] = d;
            distances[layout_.buckets[step.branch].offset + step.branch_position] = d;
        }
    }

    template <class Fn>
    void neighbors(int v, int prev, Fn visit) const
    {
        const auto parent = parents_[v];
        if (parent >= 0 && parent != prev && !removed_[parent])
        {
            visit(parent, v);
        }
        for (int child = first_[v]; child < first_[v + 1]; ++child)
        {
            if (child != prev && !removed_[child])
            {
                visit(child, child);
            }
        }
    }

    template <bool Uniform>
    void process(Part part)
    {
        const auto [centroid, depth, length] = part;
        const auto all = static_cast<int>(layout_.buckets.size());
        auto &whole = layout_.buckets.emplace_back();
        const auto save = [&](int v, ContourStep step)
        {
            layout_.steps[layout_.paths[v].begin + depth] = step;
        };
        if (length)
        {
            whole.size = length;
            assign_offsets(all);
            const auto start = Uniform ? 0 : static_cast<int>(layout_.weighted->positions.size());
            ContourPosition coordinate;
            int prev = -1, v = centroid;
            for (int i = 0; i < length; ++i)
            {
                save(v, {all, ContourLayout::kLine, i, start});
                if constexpr (!Uniform)
                {
                    layout_.weighted->positions.push_back(coordinate);
                }
                neighbors(v, prev, [&](int to, int edge)
                          {
                              if constexpr (!Uniform)
                              {
                                  coordinate = coordinate.shift(weights_[edge]);
                              }
                              prev = v;
                              v = to;
                          });
            }
            return;
        }
        removed_[centroid] = true;
        whole.size = 1;
        save(centroid, {all, -1, 0, 0});
        members_.clear();
        neighbors(centroid, -1, [&](int start, int edge)
                  {
                      const auto id = static_cast<int>(layout_.buckets.size());
                      auto &branch = layout_.buckets.emplace_back();
                      auto i = members_.size();
                      members_.push_back({start, centroid, Uniform ? 1 : weights_[edge]});
                      for (; i < members_.size(); ++i)
                      {
                          const auto [v, parent, d] = members_[i];
                          const auto pos = Uniform ? static_cast<int>(d) : 0;
                          save(v, {all, id, pos, pos - 1});
                          neighbors(v, parent, [&](int to, int edge_id)
                                    {
                                        members_.push_back({to, v, Uniform ? d + 1 : contour_distance_add(d, weights_[edge_id])});
                                    });
                      }
                      if constexpr (Uniform)
                      {
                          branch.size = static_cast<std::size_t>(members_.back().distance);
                          whole.size = std::max(whole.size, branch.size + 1);
                      }
                  });
        if constexpr (!Uniform)
        {
            weighted_ranks(all, depth);
        }
        else
        {
            assign_offsets(all);
        }
    }

public:
    // 幅優先順に番号を振り直し、v の子を [first_[v],first_[v+1]) に並べる。
    ContourLayoutBuilder(ContourGraph graph, ContourLayout &layout, bool uniform)
        : first_(graph.size() + 1), layout_(layout), removed_(graph.size()), parents_(graph.size(), -1), sizes_(graph.size())
    {
        if (!uniform)
        {
            weights_.resize(graph.size());
        }
        order_.reserve(graph.size());
        order_.push_back(0);
        removed_[0] = true;
        for (std::size_t i = 0; i < order_.size(); ++i)
        {
            first_[i] = static_cast<int>(order_.size());
            for (auto [to, length] : graph[order_[i]])
            {
                if (removed_[to])
                {
                    continue;
                }
                removed_[to] = true;
                parents_[order_.size()] = static_cast<int>(i);
                if (!uniform)
                {
                    weights_[order_.size()] = length;
                }
                order_.push_back(to);
            }
        }
        first_.back() = static_cast<int>(graph.size());
#ifndef SKIP_RUNTIME_CHECKS
        if (order_.size() != graph.size())
        {
            throw std::invalid_argument("TreeContourIndex: graph is not a tree");
        }
#endif
        std::fill(removed_.begin(), removed_.end(), 0);
    }

    void run()
    {
        decompose();
        std::fill(removed_.begin(), removed_.end(), 0);
        layout_.steps.resize(step_count_);
        // 成分ごとに全体の表を 1 個、親子関係ごとに枝の表を 1 個だけ作る。
        // process 内で使う表への参照は、この確保により無効にならない。
        layout_.buckets.reserve(2 * parts_.size() - 1);
        if (weights_.empty())
        {
            for (auto p : parts_)
            {
                process<true>(p);
            }
        }
        else
        {
            layout_.weighted = std::make_unique<ContourLayout::Weighted>();
            // 各段で全体と枝の最大 2 個の順位を持つ。各頂点の最終段では枝がない。
            layout_.weighted->distances = std::make_unique_for_overwrite<ContourDistance[]>(2 * step_count_ - order_.size());

            for (auto p : parts_)
            {
                process<false>(p);
            }
        }
        // 公開 API が参照する添字は入力の頂点番号。
        auto paths = layout_.paths;
        for (std::size_t i = 0; i < order_.size(); ++i)
        {
            layout_.paths[order_[i]] = paths[i];
        }
    }
};

inline void count_contour_edge(ContourGraph &graph, TreeContourEdge edge, [[maybe_unused]] int n)
{
    const auto [u, v, length] = edge;
#ifndef SKIP_RUNTIME_CHECKS
    if (u < 0 || u >= n || v < 0 || v >= n)
    {
        throw std::out_of_range("TreeContourIndex: vertex out of range");
    }
    if (length < 0)
    {
        throw std::invalid_argument("TreeContourIndex: negative edge length");
    }
#endif
    ++graph.offsets[u];
    ++graph.offsets[v];
}

template <class Edge>
std::shared_ptr<const ContourLayout> build_contour_layout(int n, std::span<const Edge> edges)
{
    constexpr int kMaxVertices = std::numeric_limits<int>::max() / 2 + 1;
    if (n < 0 || n > kMaxVertices)
    {
        throw std::length_error("TreeContourIndex: vertex count exceeds capacity");
    }
    if (edges.size() != static_cast<std::size_t>(std::max(0, n - 1)))
    {
        throw std::invalid_argument("TreeContourIndex: incorrect number of edges");
    }

    auto result = std::make_shared<ContourLayout>();
    if (n == 0)
    {
        return result;
    }
    if (n == 1)
    {
        result->paths.push_back({0, 1});
        result->steps.push_back({0, -1, 0, 0});
        result->buckets.push_back({1, 0});
        result->cells = 1;
        return result;
    }
    ContourGraph graph(n);
    result->scale = contour_edge(edges.front()).length;
    bool uniform = true;
    for (const auto &input : edges)
    {
        uniform &= result->scale == contour_edge(input).length;
        count_contour_edge(graph, contour_edge(input), n);
    }
    for (int v = 1; v <= n; ++v)
    {
        graph.offsets[v] += graph.offsets[v - 1];
    }
    for (const auto &input : edges)
    {
        const auto [u, v, w] = contour_edge(input);
        graph.arcs[--graph.offsets[u]] = {v, w};
        graph.arcs[--graph.offsets[v]] = {u, w};
    }
    result->paths.resize(n);
    ContourLayoutBuilder(std::move(graph), *result, uniform).run();
    // 全ての辺長が等しければ全体の表の要素数は最大の辺数距離 + 1。
    result->bound = static_cast<int>(std::min<std::size_t>(n, 2 * result->buckets.front().size - 1));
    return result;
}

inline void check_contour_values(std::size_t supplied, int n)
{
    if (supplied != 0 && supplied != static_cast<std::size_t>(n))
    {
        throw std::invalid_argument("tree contour: incorrect number of initial values");
    }
}

template <class T>
class ContourFenwick
{
    std::vector<T> values_;

public:
    explicit ContourFenwick(std::size_t size) : values_(size)
    {
    }

    void append_initial(const ContourBucket &bucket, std::size_t pos, const T &value)
    {
        values_[bucket.offset + pos] += value;
    }

    void build(const ContourLayout &layout)
    {
        for (const auto &bucket : layout.buckets)
        {
            const auto size = bucket.size;
            for (std::size_t i = 0; i < size; ++i)
            {
                const auto parent = i | (i + 1);
                if (parent < size)
                {
                    values_[bucket.offset + parent] += values_[bucket.offset + i];
                }
            }
        }
    }

    template <bool Subtract = false>
    void add(const ContourBucket &bucket, std::size_t pos, const T &value)
    {
        for (; pos < bucket.size; pos |= pos + 1)
        {
            if constexpr (Subtract)
            {
                values_[bucket.offset + pos] -= value;
            }
            else
            {
                values_[bucket.offset + pos] += value;
            }
        }
    }

    T prefix(const ContourBucket &bucket, std::size_t count) const
    {
        T result{};
        for (; count != 0; count &= count - 1)
        {
            result += values_[bucket.offset + count - 1];
        }
        return result;
    }
};
} // namespace detail

class TreeContourIndex
{
    std::shared_ptr<const detail::ContourLayout> layout_;

    explicit TreeContourIndex(std::shared_ptr<const detail::ContourLayout> layout) : layout_(std::move(layout))
    {
    }

    template <class T>
    friend class VertexAddContourSum;
    template <class T>
    friend class ContourAddVertexGet;

    std::size_t cells() const noexcept
    {
        return layout_ ? layout_->cells : 0;
    }

    void check_vertex([[maybe_unused]] int v) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (v < 0 || v >= size())
        {
            throw std::out_of_range("tree contour: vertex out of range");
        }
#endif
    }

public:
    TreeContourIndex(int n, std::span<const std::pair<int, int>> edges)
        : TreeContourIndex(detail::build_contour_layout(n, edges))
    {
    }

    static TreeContourIndex weighted(int n, std::span<const TreeContourEdge> edges)
    {
        return TreeContourIndex(detail::build_contour_layout(n, edges));
    }

    int size() const noexcept
    {
        return layout_ ? static_cast<int>(layout_->paths.size()) : 0;
    }
};

template <class T = std::int64_t>
class VertexAddContourSum
{
    TreeContourIndex index_;
    detail::ContourFenwick<T> tree_;

public:
    explicit VertexAddContourSum(TreeContourIndex index, std::span<const T> initial = {})
        : index_(std::move(index)), tree_(index_.cells())
    {
        detail::check_contour_values(initial.size(), index_.size());
        if (!initial.empty())
        {
            const auto &layout = *index_.layout_;
            for (std::size_t v = 0; v < initial.size(); ++v)
            {
                for (const auto &step : layout.path(v))
                {
                    tree_.append_initial(layout.buckets[step.all], step.all_position, initial[v]);
                    if (step.branch >= 0)
                    {
                        tree_.append_initial(layout.buckets[step.branch], step.branch_position, initial[v]);
                    }
                }
            }
            tree_.build(layout);
        }
    }

    void add(int v, const T &delta)
    {
        index_.check_vertex(v);
        const auto &layout = *index_.layout_;
        for (const auto &step : layout.path(v))
        {
            tree_.add(layout.buckets[step.all], step.all_position, delta);
            if (step.branch >= 0)
            {
                tree_.add(layout.buckets[step.branch], step.branch_position, delta);
            }
        }
    }

    T sum(int v, std::int64_t left, std::int64_t right) const
    {
        index_.check_vertex(v);
        T result{};
        index_.layout_->ranges(v, left, right, [&](const auto &bucket, std::size_t a, std::size_t b, bool branch)
                               {
                                   auto value = tree_.prefix(bucket, b);
                                   value -= tree_.prefix(bucket, a);
                                   if (branch)
                                   {
                                       result -= value;
                                   }
                                   else
                                   {
                                       result += value;
                                   }
                               });
        return result;
    }
};

template <class T, class Allocator>
VertexAddContourSum(TreeContourIndex, const std::vector<T, Allocator> &)
    -> VertexAddContourSum<T>;

template <class T = std::int64_t>
class ContourAddVertexGet
{
    TreeContourIndex index_;
    detail::ContourFenwick<T> tree_;
    std::vector<T> initial_;

public:
    explicit ContourAddVertexGet(TreeContourIndex index, std::span<const T> initial = {})
        : index_(std::move(index)), tree_(index_.cells()), initial_(index_.size())
    {
        detail::check_contour_values(initial.size(), index_.size());
        std::copy(initial.begin(), initial.end(), initial_.begin());
    }

    void add_range(int v, std::int64_t left, std::int64_t right, const T &delta)
    {
        index_.check_vertex(v);
        index_.layout_->ranges(v, left, right, [&](const auto &bucket, std::size_t a, std::size_t b, bool)
                               {
                                   tree_.add(bucket, a, delta);
                                   tree_.template add<true>(bucket, b, delta);
                               });
    }

    T get(int v) const
    {
        index_.check_vertex(v);
        auto result = initial_[v];
        const auto &layout = *index_.layout_;
        for (const auto &step : layout.path(v))
        {
            result += tree_.prefix(layout.buckets[step.all], step.all_position + 1);
            if (step.branch >= 0)
            {
                result -= tree_.prefix(layout.buckets[step.branch], step.branch_position + 1);
            }
        }
        return result;
    }
};

template <class T, class Allocator>
ContourAddVertexGet(TreeContourIndex, const std::vector<T, Allocator> &)
    -> ContourAddVertexGet<T>;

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


#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    int n, q;
    verify_in >> n >> q;
    std::vector<std::int64_t> initial(n);
    for (auto &value : initial)
    {
        verify_in >> value;
    }
    std::vector<std::pair<int, int>> edges(n - 1);
    for (auto &[u, v] : edges)
    {
        verify_in >> u >> v;
    }
    VertexAddContourSum<> work(TreeContourIndex(n, edges), initial);
    for (int i = 0; i < q; ++i)
    {
        int type, v;
        verify_in >> type >> v;
        if (type == 0)
        {
            std::int64_t delta = 0;
            verify_in >> delta;
            work.add(v, delta);
        }
        else
        {
            int l, r;
            verify_in >> l >> r;
            verify_out << work.sum(v, l, r) << '\n';
        }
    }
}
