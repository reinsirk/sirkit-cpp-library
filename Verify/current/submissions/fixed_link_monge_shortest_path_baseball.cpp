#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: a4af36cc62b6e21b52e607cffbbfa686bfefcab09f83fd4f51f18745b00d73dc
// Verify: https://atcoder.jp/contests/abc355/tasks/abc355_g
// Submission: https://atcoder.jp/contests/abc355/submissions/81385720

// Library: Algorithm/Fixed_Link_Monge_Shortest_Path.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（区間併合と辺数の調整）: https://arxiv.org/html/2611.37194v1
// 参考（同じ費用の経路の交換）: https://arxiv.org/html/2408.00227v1#S3
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/fixed_link_monge_shortest_path.md
//
// API一覧
// fixed_link_monge_shortest_path(n,k,cost): 0..n-1の完全な前向きDAGで、0からn-1へちょうどk辺の最短路。
// FixedLinkMongePath<T>{weight,vertices}: 最小重みと始点・終点を含む頂点列。同値なら最適経路の1つ。
// n>=2なら1<=k<n。n=1,k=0では重み0・頂点列{0}。cost(a,b)はa<bの辺の重みを返す。
// cost(a,c)+cost(b,d)<=cost(a,d)+cost(b,c)（a<b<c<d）が必要。負の重みも可。
// T{}は0。加減算・順序比較を正確に行えること。計算途中の値もTに収まること。
// n>=2ではh=min(k-1,n-1-k)。重み取得とTの演算がO(1)なら時間O(n log(h+2))・領域O(n)。
//
// [同梱のMonge最短路]
// monge_shortest_paths(n,cost,initial={}): 0..n-1の頂点でj<iの辺j→iを持つDAGの頂点0からの最短路。
// cost(a,c)+cost(b,d)<=cost(a,d)+cost(b,c)（a<b<c<d）が必要。
// cost(j,i)はj<iかつjの距離を確定したあとだけ呼ぶ。iの呼び出し順は単調とは限らない。
// distances[i]は最短距離、predecessors[i]は同値のとき最小の直前頂点。始点の直前頂点は-1。
// cost・加算・比較がO(1)なら時間・領域ともO(n+1)。加算と比較は正確に行えること。
//
// [同梱のMonge行列探索]
// monotone_minima(h,w,better): 各行の最左最適列が非減少な行列。O(h+w log(h+1))時間・O(h)領域。
// smawk(h,w,better): 部分行列でも最左最適列が非減少な行列。O(h+w)時間・領域。
// better(i,j,k)は行iでkがjより真に良いときtrue。0始まり。列が0なら各行-1。h,w>=0。
// min_plus_convolution_convex_arbitrary(a,b): aが凸。O(|a|+|b|)時間・領域。
// min_plus_convolution_convex_convex(a,b): a,bが凸。O(|a|+|b|)時間、結果以外O(1)領域。
// 凸は隣接差分が非減少。min-plusの和と大小比較はTで丸めず正確に扱えること。片方が空なら空列。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstddef>
#include <functional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_MONGE_SHORTEST_PATHS_DEFINED
#define SIRKIT_MONGE_SHORTEST_PATHS_DEFINED

template<class T>
struct MongeShortestPathResult
{
    std::vector<T> distances;
    std::vector<int> predecessors;
};

namespace detail
{
template<class T, class Cost>
class OnlineMongeRows
{
public:
    OnlineMongeRows(int rows, const std::vector<T> &distance, Cost &cost)
        : distance_(distance), cost_(cost)
    {
        int stride = 1;
        for (;;)
        {
            levels_.emplace_back(rows, stride);
            if (rows < 2)
            {
                break;
            }
            rows /= 2;
            stride *= 2;
        }
    }

    T evaluate(int from, int to) const
    {
        return distance_[from] + std::invoke(cost_, from, to);
    }

    int next()
    {
        return NextRow(0);
    }

private:
    struct Column
    {
        int local;
        int original;
    };

    struct Level
    {
        int rows;
        int stride;
        int next_row = 0;
        int previous = 0;
        int pending = 0;
        std::vector<Column> reduced;

        Level(int row_count, int row_stride) : rows(row_count), stride(row_stride)
        {
            reduced.reserve(rows / 2);
        }
    };

    const std::vector<T> &distance_;
    Cost &cost_;
    std::vector<Level> levels_;

    int OriginalColumn(int level, int column) const
    {
        return level == 0 ? column : levels_[level - 1].reduced[column].original;
    }

    bool Better(int level, int row, int current, int candidate) const
    {
        const int to = (row + 1) * levels_[level].stride;
        return evaluate(OriginalColumn(level, candidate), to) <
               evaluate(OriginalColumn(level, current), to);
    }

    void ReduceColumns(int level, int row)
    {
        auto &state = levels_[level];
        const int first = row == 0 ? 0 : row - 1;
        for (int candidate = first; candidate <= row; ++candidate)
        {
            while (!state.reduced.empty())
            {
                const int k = static_cast<int>(state.reduced.size()) - 1;
                // 下位のk行は元の2k+1行で、2k列までを使う。
                // 新しい列が範囲外なら、それまでに確定した列を取り除かない。
                if (candidate > 2 * k || !Better(level, 2 * k + 1, state.reduced.back().local, candidate))
                {
                    break;
                }
                state.reduced.pop_back();
            }
            if (state.reduced.size() < static_cast<std::size_t>(state.rows / 2))
            {
                state.reduced.push_back({candidate, OriginalColumn(level, candidate)});
            }
        }
    }

    int NextRow(int level)
    {
        auto &state = levels_[level];
        const int row = state.next_row++;
        if (row % 2 != 0)
        {
            // 直前の処理では未確定だった最後の列だけを比べる。
            state.previous = Better(level, row, state.pending, row) ? row : state.pending;
            return state.previous;
        }

        int upper = row;
        if (row + 1 < state.rows)
        {
            ReduceColumns(level, row);
            const int reduced = NextRow(level + 1);
            upper = state.reduced[reduced].local;
        }
        state.pending = upper;
        // 前の行と、現在の列だけを使った次の行の答えが探索範囲を挟む。
        // 各段でこの範囲を左から右へ詰めるため、走査の合計は行数に比例する。
        int best = state.previous;
        for (int column = best + 1; column <= upper; ++column)
        {
            if (Better(level, row, best, column))
            {
                best = column;
            }
        }
        state.previous = best;
        return best;
    }
};
} // namespace detail

template<class Cost, class T = std::remove_cvref_t<std::invoke_result_t<Cost &, int, int>>>
MongeShortestPathResult<T> monge_shortest_paths(int n, Cost cost, std::type_identity_t<T> initial = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n < 0)
    {
        throw std::invalid_argument("monge_shortest_paths: negative size");
    }
#endif
    MongeShortestPathResult<T> result;
    if (n == 0)
    {
        return result;
    }
    result.distances.reserve(n);
    result.predecessors.reserve(n);
    result.distances.push_back(std::move(initial));
    result.predecessors.push_back(-1);
    detail::OnlineMongeRows<T, Cost> rows(n - 1, result.distances, cost);
    for (int to = 1; to < n; ++to)
    {
        const int from = rows.next();
        result.predecessors.push_back(from);
        result.distances.push_back(rows.evaluate(from, to));
    }
    return result;
}

#endif


} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <algorithm>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstddef>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <limits>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <numeric>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <stdexcept>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_MONGE_OPTIMIZATION_DEFINED
#define SIRKIT_MONGE_OPTIMIZATION_DEFINED

namespace detail
{
inline void CheckMongeDimensions([[maybe_unused]] int height, [[maybe_unused]] int width)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (height < 0 || width < 0)
    {
        throw std::invalid_argument("row minima: negative dimensions");
    }
#endif
}

template <class Compare>
void SmawkRows(const std::vector<int> &rows, const std::vector<int> &columns, Compare &better, std::vector<int> &answer)
{
    if (rows.empty())
    {
        return;
    }
    std::vector<int> candidates;
    candidates.reserve(std::min(rows.size(), columns.size()));
    for (int column : columns)
    {
        // 現在の列数に対応する行で、右の列に負けた列を除く。
        while (!candidates.empty() && better(rows[candidates.size() - 1], candidates.back(), column))
        {
            candidates.pop_back();
        }
        if (candidates.size() < rows.size())
        {
            candidates.push_back(column);
        }
    }

    std::vector<int> odd;
    odd.reserve(rows.size() / 2);
    for (std::size_t i = 1; i < rows.size(); i += 2)
    {
        odd.push_back(rows[i]);
    }
    SmawkRows(odd, candidates, better, answer);

    std::size_t left = 0, right = 0;
    for (std::size_t i = 0; i < rows.size(); i += 2)
    {
        const int row = rows[i];
        if (i + 1 < rows.size())
        {
            while (candidates[right] != answer[rows[i + 1]])
            {
                ++right;
            }
        }
        else
        {
            right = candidates.size() - 1;
        }
        int best = candidates[left];
        for (std::size_t j = left + 1; j <= right; ++j)
        {
            if (better(row, best, candidates[j]))
            {
                best = candidates[j];
            }
        }
        answer[row] = best;
        left = right;
    }
}

inline int CheckedMinPlusLength(std::size_t n, std::size_t m)
{
    constexpr auto kLimit = static_cast<std::size_t>(std::numeric_limits<int>::max());
    if (n > kLimit || m > kLimit - n + 1)
    {
        throw std::length_error("min-plus convolution: result length");
    }
    return static_cast<int>(n + m - 1);
}
} // namespace detail

template <class Compare>
std::vector<int> monotone_minima(int height, int width, Compare better)
{
    detail::CheckMongeDimensions(height, width);
    std::vector<int> answer(height, -1);
    if (width == 0)
    {
        return answer;
    }
    const auto solve = [&](const auto &self, int top, int bottom, int left, int right) -> void
    {
        if (top == bottom)
        {
            return;
        }
        const int row = std::midpoint(top, bottom);
        int best = left;
        for (int column = left + 1; column <= right; ++column)
        {
            if (better(row, best, column))
            {
                best = column;
            }
        }
        answer[row] = best;
        self(self, top, row, left, best);
        self(self, row + 1, bottom, best, right);
    };
    solve(solve, 0, height, 0, width - 1);
    return answer;
}

template <class Compare>
std::vector<int> smawk(int height, int width, Compare better)
{
    detail::CheckMongeDimensions(height, width);
    std::vector<int> answer(height, -1);
    if (height == 0 || width == 0)
    {
        return answer;
    }
    std::vector<int> rows(height), columns(width);
    std::iota(rows.begin(), rows.end(), 0);
    std::iota(columns.begin(), columns.end(), 0);
    detail::SmawkRows(rows, columns, better, answer);
    return answer;
}

template <class T>
std::vector<T> min_plus_convolution_convex_arbitrary(const std::vector<T> &a, const std::vector<T> &b)
{
    if (a.empty() || b.empty())
    {
        return {};
    }
    const int length = detail::CheckedMinPlusLength(a.size(), b.size());
    const int n = static_cast<int>(a.size()), m = static_cast<int>(b.size());
    const auto category = [n](int index)
    {
        // 有効列、右側の範囲外、左側の範囲外の順。同じ側では有効範囲に近い列が良い。
        if (index < 0)
        {
            return 1;
        }
        return index < n ? 0 : 2;
    };
    const auto indices = smawk(length, m, [&](int row, int current, int candidate)
                               {
                                   const int left_index = row - current, right_index = row - candidate;
                                   const int left_class = category(left_index), right_class = category(right_index);
                                   if (left_class != right_class)
                                   {
                                       return right_class < left_class;
                                   }
                                   if (left_class != 0)
                                   {
                                       return left_class == 2; // SMAWKの比較はcurrent < candidate。
                                   }
                                   return a[right_index] + b[candidate] < a[left_index] + b[current];
                               });
    std::vector<T> result;
    result.reserve(length);
    for (int i = 0; i < length; ++i)
    {
        result.push_back(a[i - indices[i]] + b[indices[i]]);
    }
    return result;
}

template <class T>
std::vector<T> min_plus_convolution_convex_convex(const std::vector<T> &a, const std::vector<T> &b)
{
    if (a.empty() || b.empty())
    {
        return {};
    }
    std::vector<T> result;
    result.reserve(detail::CheckedMinPlusLength(a.size(), b.size()));
    std::size_t i = 0, j = 0;
    result.push_back(a[i] + b[j]);
    while (i + 1 < a.size() && j + 1 < b.size())
    {
        // 差の値を計算せず、候補となる和で次の傾きを比較する。
        if (a[i + 1] + b[j] < a[i] + b[j + 1])
        {
            ++i;
        }
        else
        {
            ++j;
        }
        result.push_back(a[i] + b[j]);
    }
    while (++i < a.size())
    {
        result.push_back(a[i] + b[j]);
    }
    while (++j < b.size())
    {
        result.push_back(a.back() + b[j]);
    }
    return result;
}

#endif


} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <algorithm>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstddef>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <functional>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <numeric>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <optional>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <queue>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <stdexcept>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <type_traits>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <utility>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

#ifndef SIRKIT_FIXED_LINK_MONGE_SHORTEST_PATH_DEFINED
#define SIRKIT_FIXED_LINK_MONGE_SHORTEST_PATH_DEFINED

template <class T>
struct FixedLinkMongePath
{
    T weight;
    std::vector<int> vertices;
};

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
template <class T>
struct FixedLinkChargedDistance
{
    T weight{};
    int signed_links = 0;

    FixedLinkChargedDistance operator+(const FixedLinkChargedDistance &other) const
    {
        return {static_cast<T>(weight + other.weight), signed_links + other.signed_links};
    }

    bool operator<(const FixedLinkChargedDistance &other) const
    {
        if (weight < other.weight)
        {
            return true;
        }
        return !(other.weight < weight) && signed_links < other.signed_links;
    }
};

template <class T, class Cost>
class FixedLinkMongeSolver
{
    using Path = FixedLinkMongePath<T>;

    struct Layer
    {
        int first;
        std::size_t offset;
    };

    struct Block
    {
        int first;
        int last;
        Path fewest{};
        Path most{};
    };

    struct Change
    {
        T difference;
        std::size_t block;
    };

    Cost &cost_;

    static int LinkCount(const Path &path)
    {
        return static_cast<int>(path.vertices.size()) - 1;
    }

    T EdgeWeight(int from, int to) const
    {
        return std::invoke(cost_, from, to);
    }

    Path WithWeight(std::vector<int> vertices) const
    {
        T weight{};
        for (std::size_t i = 1; i < vertices.size(); ++i)
        {
            weight = weight + EdgeWeight(vertices[i - 1], vertices[i]);
        }
        return {std::move(weight), std::move(vertices)};
    }

    Path ExtremePath(int first, int last, const T &charge, int sign) const
    {
        const auto result = monge_shortest_paths(last - first + 1, [&](int from, int to) {
            const auto weight = static_cast<T>(EdgeWeight(first + from, first + to) + charge);
            return FixedLinkChargedDistance<T>{weight, sign};
        });
        std::vector<int> vertices;
        vertices.reserve(static_cast<std::size_t>(sign * result.distances.back().signed_links) + 1);
        for (int local = last - first; local != -1; local = result.predecessors[local])
        {
            vertices.push_back(first + local);
        }
        std::reverse(vertices.begin(), vertices.end());
        return WithWeight(std::move(vertices));
    }

    Path NeighboringPath(const Path &path, int direction) const
    {
        const int count = LinkCount(path) + direction;
        const int start = path.vertices.front();
        const int end = path.vertices.back();
        std::vector<Layer> layers;
        layers.reserve(count);
        std::vector<int> predecessor;
        predecessor.reserve(2 * static_cast<std::size_t>(end - start));
        std::vector<T> previous{T{}};
        std::vector<T> distance;
        int previous_first = start;
        for (int i = 1; i <= count; ++i)
        {
            int first = end;
            int last = end;
            if (i != count)
            {
                const int boundary = direction == 1 ? i - 1 : i;
                first = std::max(start + 1, path.vertices[boundary]);
                last = std::min(end - 1, path.vertices[boundary + 1]);
            }
            // 前の層の到達可能な最初の頂点より右だけが到達可能。
            first = std::max(first, previous_first + 1);
            const auto offset = predecessor.size();
            layers.push_back({first, offset});
            const int height = last - first + 1;
            predecessor.resize(offset + height);
            distance.resize(height);
            const int width = static_cast<int>(previous.size());
            const auto evaluate = [&](int column, int row) {
                return previous[column] + EdgeWeight(previous_first + column, first + row);
            };
            const auto store = [&](int row, int column) {
                predecessor[offset + row] = previous_first + column;
                distance[row] = evaluate(column, row);
            };
            const auto scan = [&](int row, int columns) {
                int best = 0;
                for (int column = 1; column < columns; ++column)
                {
                    if (evaluate(column, row) < evaluate(best, row))
                    {
                        best = column;
                    }
                }
                store(row, best);
            };
            // 隣り合う層が端点を共有する行だけ、自分自身を候補から外す。
            const bool common_boundary = first == previous_first + width - 1;
            if (common_boundary)
            {
                scan(0, width - 1);
            }
            const int full_height = height - common_boundary;
            if (width == 1)
            {
                for (int row = common_boundary; row < height; ++row)
                {
                    store(row, 0);
                }
            }
            else if (full_height == 1)
            {
                scan(common_boundary, width);
            }
            else if (full_height > 1)
            {
                const auto minima = smawk(full_height, width, [&](int row, int current, int candidate) {
                    return evaluate(candidate, row + common_boundary) < evaluate(current, row + common_boundary);
                });
                for (int row = 0; row < full_height; ++row)
                {
                    store(row + common_boundary, minima[row]);
                }
            }
            previous_first = first;
            previous.swap(distance);
        }

        std::vector<int> vertices(static_cast<std::size_t>(count) + 1);
        vertices[count] = end;
        for (int i = count; i > 0; --i)
        {
            const auto &layer = layers[i - 1];
            vertices[i - 1] = predecessor[layer.offset + (vertices[i] - layer.first)];
        }
        return {std::move(previous.front()), std::move(vertices)};
    }

    T Adjust(std::vector<Block> &blocks, int remaining, int direction) const
    {
        const auto worse = [](const Change &left, const Change &right) {
            return right.difference < left.difference;
        };
        std::priority_queue<Change, std::vector<Change>, decltype(worse)> changes(worse);
        std::vector<Path> replacement(blocks.size());
        const auto current = [direction](Block &block) -> Path & {
            return direction == 1 ? block.most : block.fewest;
        };
        const auto schedule = [&](std::size_t i) {
            auto &block = blocks[i];
            const auto &path = current(block);
            const int count = LinkCount(path) + direction;
            if (1 <= count && count <= block.last - block.first)
            {
                replacement[i] = NeighboringPath(path, direction);
                changes.push({static_cast<T>(replacement[i].weight - path.weight), i});
            }
        };
        for (std::size_t i = 0; i < blocks.size(); ++i)
        {
            schedule(i);
        }
        for (;;)
        {
            const auto change = changes.top();
            changes.pop();
            current(blocks[change.block]) = std::move(replacement[change.block]);
            if (--remaining == 0)
            {
                // 最後に交換した2経路が同点になる加算額。
                return direction == 1 ? T{} - change.difference : change.difference;
            }
            schedule(change.block);
        }
    }

    Path UnitPath(int first, int last) const
    {
        std::vector<int> vertices(last - first + 1);
        std::iota(vertices.begin(), vertices.end(), first);
        return WithWeight(std::move(vertices));
    }

    Path ExchangePath(Path fewest, Path most, int count) const
    {
        const int offset = count - LinkCount(fewest);
        if (offset == 0)
        {
            return fewest;
        }
        if (count == LinkCount(most))
        {
            return most;
        }
        // 辺を交換しても合計費用が増えない、最初の包含を探す。
        int split = 1;
        while (fewest.vertices[split] < most.vertices[offset + split])
        {
            ++split;
        }
        std::vector<int> vertices;
        vertices.reserve(static_cast<std::size_t>(count) + 1);
        vertices.insert(vertices.end(), most.vertices.begin(), most.vertices.begin() + offset + split);
        vertices.insert(vertices.end(), fewest.vertices.begin() + split, fewest.vertices.end());
        return WithWeight(std::move(vertices));
    }

public:
    explicit FixedLinkMongeSolver(Cost &cost) : cost_(cost) {}

    Path Solve(int last, int k) const
    {
        if (k == 1)
        {
            return {EdgeWeight(0, last), {0, last}};
        }
        if (k == last)
        {
            return UnitPath(0, last);
        }

        const int count = std::min(k, last - k + 1);
        std::vector<Block> blocks;
        blocks.reserve(count);
        for (int i = 0, first = 0; i < count; ++i)
        {
            const int end = first + last / count + (i < last % count);
            blocks.push_back({first, end});
            first = end;
        }
        // 加算額が未設定なら、全区間で直通辺だけを使う。
        std::optional<T> charge;
        if (count != k)
        {
            for (auto &block : blocks)
            {
                block.fewest = UnitPath(block.first, block.last);
            }
            charge = Adjust(blocks, last - k, -1);
        }

        for (;;)
        {
            std::vector<Block> merged;
            merged.reserve((blocks.size() + 1) / 2);
            for (std::size_t i = 0; i < blocks.size(); i += 2)
            {
                merged.push_back({blocks[i].first, blocks[std::min(i + 1, blocks.size() - 1)].last});
            }
            blocks = std::move(merged);
            int fewest = 0;
            int most = 0;
            for (auto &block : blocks)
            {
                if (charge)
                {
                    block.fewest = ExtremePath(block.first, block.last, *charge, 1);
                    block.most = ExtremePath(block.first, block.last, *charge, -1);
                }
                else
                {
                    block.fewest = block.most = {EdgeWeight(block.first, block.last), {block.first, block.last}};
                }
                fewest += LinkCount(block.fewest);
                most += LinkCount(block.most);
            }
            if (most < k)
            {
                charge = Adjust(blocks, k - most, 1);
                if (blocks.size() == 1)
                {
                    return std::move(blocks.front().most);
                }
            }
            else if (fewest > k)
            {
                charge = Adjust(blocks, fewest - k, -1);
                if (blocks.size() == 1)
                {
                    return std::move(blocks.front().fewest);
                }
            }
            else if (blocks.size() == 1)
            {
                return ExchangePath(std::move(blocks.front().fewest), std::move(blocks.front().most), k);
            }
        }
    }
};
} // namespace reinsirk::detail

template <class Cost, class T = std::remove_cvref_t<std::invoke_result_t<Cost &, int, int>>>
    requires (!std::is_integral_v<T> || std::is_signed_v<T>)
FixedLinkMongePath<T> fixed_link_monge_shortest_path(int n, int k, Cost cost)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0 || k < 0 || k >= n || (k == 0 && n != 1))
    {
        throw std::invalid_argument("fixed_link_monge_shortest_path: invalid vertex or edge count");
    }
#endif
    if (n == 1)
    {
        return {T{}, {0}};
    }
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::FixedLinkMongeSolver<T, Cost>(cost).Solve(n - 1, k);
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


#include <cstdint>
#include <cstdlib>
#include <vector>

int main()
{
    int n{}, k{};
    verify_in >> n >> k;
    std::vector<std::int64_t> sum(n + 1), moment(n + 1);
    for (int i = 1; i <= n; ++i)
    {
        std::int64_t p{};
        verify_in >> p;
        sum[i] = sum[i - 1] + p;
        moment[i] = moment[i - 1] + p * i;
    }

    const auto result = sirkit::fixed_link_monge_shortest_path(n + 2, k + 1, [&](int from, int to) -> std::int64_t {
        if (to == n + 1)
        {
            if (from == 0)
            {
                // この辺は不等式の右辺にだけ現れ、選択点がある経路では使わない。
                return 2 * n * sum[n];
            }
            return moment[n] - moment[from] - from * (sum[n] - sum[from]);
        }
        if (from == 0)
        {
            return to * sum[to - 1] - moment[to - 1];
        }
        const int mid = (from + to) / 2;
        const auto left = (moment[mid] - moment[from]) - from * (sum[mid] - sum[from]);
        const auto right = to * (sum[to - 1] - sum[mid]) - (moment[to - 1] - moment[mid]);
        return left + right;
    });

    // 復元した選択点に対して、各位置から最も近い点までの距離を集計する。
    std::int64_t answer = 0;
    int center = 1;
    for (int i = 1; i <= n; ++i)
    {
        while (center < k && 2 * i > result.vertices[center] + result.vertices[center + 1])
        {
            ++center;
        }
        answer += std::abs(i - result.vertices[center]) * (sum[i] - sum[i - 1]);
    }
    verify_out << answer << '\n';
}
