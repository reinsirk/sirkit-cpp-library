// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Geometry/Minkowski_Sum.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/minkowski_sum.md
//
// API一覧
// minkowski_sum(left, right): 整数座標の凸多角形2つのミンコフスキー和の頂点を返す。
// 入力の頂点数をN, MとしてO(N+M+1)時間・領域。
// 頂点は境界順（時計回り・反時計回り）。点、線分、連続する重複点、辺上の中間点も扱う。
// 戻り値は(y, x)が最小の頂点から反時計回り。始点の再掲と辺上の中間点を除く。
// 一方が空なら空を返す。各軸の座標幅がuint32_t、和の座標がint64_tを超える場合はoverflow_error。
// 通常版では、一直線上の入力を除き凸多角形の境界順でない場合にinvalid_argument。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_MINKOWSKI_SUM_DEFINED
#define SIRKIT_MINKOWSKI_SUM_DEFINED

namespace detail
{
using MinkowskiPoint = std::pair<std::int64_t, std::int64_t>;

inline bool MinkowskiPointLess(const MinkowskiPoint &a, const MinkowskiPoint &b)
{
    return std::pair(a.second, a.first) < std::pair(b.second, b.first);
}

inline MinkowskiPoint MinkowskiDirection(const MinkowskiPoint &from, const MinkowskiPoint &to)
{
    return {to.first - from.first, to.second - from.second};
}

inline MinkowskiPoint MinkowskiEdge(const std::vector<MinkowskiPoint> &polygon, std::size_t i)
{
    const auto next = i + 1 == polygon.size() ? 0 : i + 1;
    return MinkowskiDirection(polygon[i], polygon[next]);
}

inline int MinkowskiCrossSign(const MinkowskiPoint &a, const MinkowskiPoint &b)
{
    // 各積の絶対値は2^64未満。負の積だけが2^64を足した値になるので、符号が同じなら直接比較できる。
    const auto left = static_cast<std::uint64_t>(a.first) * static_cast<std::uint64_t>(b.second);
    const auto right = static_cast<std::uint64_t>(a.second) * static_cast<std::uint64_t>(b.first);
    const bool left_negative = left != 0 && ((a.first < 0) != (b.second < 0));
    const bool right_negative = right != 0 && ((a.second < 0) != (b.first < 0));
    if (left_negative != right_negative)
    {
        return left_negative ? -1 : 1;
    }
    return (left > right) - (left < right);
}

inline bool MinkowskiLowerHalf(const MinkowskiPoint &direction)
{
    return direction.second < 0 || (direction.second == 0 && direction.first < 0);
}

inline int MinkowskiAngleOrder(const MinkowskiPoint &a, const MinkowskiPoint &b)
{
    const bool a_lower = MinkowskiLowerHalf(a);
    const bool b_lower = MinkowskiLowerHalf(b);
    if (a_lower != b_lower)
    {
        return a_lower ? 1 : -1;
    }
    return -MinkowskiCrossSign(a, b);
}

struct MinkowskiBounds
{
    std::int64_t min_x;
    std::int64_t max_x;
    std::int64_t min_y;
    std::int64_t max_y;

    bool is_point() const
    {
        return min_x == max_x && min_y == max_y;
    }
};

inline MinkowskiBounds MinkowskiGetBounds(std::span<const MinkowskiPoint> polygon)
{
    auto [min_x, min_y] = polygon.front();
    auto [max_x, max_y] = polygon.front();
    for (const auto &[x, y] : polygon.subspan(1))
    {
        min_x = std::min(min_x, x);
        max_x = std::max(max_x, x);
        min_y = std::min(min_y, y);
        max_y = std::max(max_y, y);
    }
    const auto check = [](std::int64_t low, std::int64_t high)
    {
        if (static_cast<std::uint64_t>(high) - static_cast<std::uint64_t>(low) >
            std::numeric_limits<std::uint32_t>::max())
        {
            throw std::overflow_error("minkowski_sum: input coordinate range is too wide");
        }
    };
    check(min_x, max_x);
    check(min_y, max_y);
    return {min_x, max_x, min_y, max_y};
}

inline void CheckMinkowskiCoordinateSum(std::int64_t a, std::int64_t b)
{
    if ((b > 0 && a > std::numeric_limits<std::int64_t>::max() - b) ||
        (b < 0 && a < std::numeric_limits<std::int64_t>::min() - b))
    {
        throw std::overflow_error("minkowski_sum: sum coordinate exceeds int64_t");
    }
}

inline std::vector<MinkowskiPoint> NormalizeMinkowskiPolygon(std::span<const MinkowskiPoint> vertices, const MinkowskiBounds &bounds)
{
    if (bounds.is_point())
    {
        return {vertices.front()};
    }
    if (bounds.min_x == bounds.max_x || bounds.min_y == bounds.max_y)
    {
        return {{bounds.min_x, bounds.min_y}, {bounds.max_x, bounds.max_y}};
    }
    if (vertices.size() == 2)
    {
        const auto [first, last] = std::minmax(vertices.front(), vertices.back(), MinkowskiPointLess);
        return {first, last};
    }
    std::vector<MinkowskiPoint> polygon;
    polygon.reserve(vertices.size());
    for (const auto &point : vertices)
    {
        if (polygon.empty() || polygon.back() != point)
        {
            polygon.push_back(point);
        }
    }
    if (polygon.front() == polygon.back())
    {
        polygon.pop_back();
    }

    const auto first = std::ranges::min_element(polygon, MinkowskiPointLess);
    const auto i = static_cast<std::size_t>(first - polygon.begin());
    const auto previous = i == 0 ? polygon.size() - 1 : i - 1;
    const int orientation = MinkowskiCrossSign(MinkowskiEdge(polygon, previous), MinkowskiEdge(polygon, i));
    if (orientation == 0)
    {
        const auto last = std::ranges::max_element(polygon, MinkowskiPointLess);
#ifndef SKIP_RUNTIME_CHECKS
        const auto axis = MinkowskiDirection(*first, *last);
        for (const auto &point : polygon)
        {
            if (MinkowskiCrossSign(axis, MinkowskiDirection(*first, point)) != 0)
            {
                throw std::invalid_argument("minkowski_sum: expected convex boundary order");
            }
        }
#endif
        return {*first, *last};
    }

    std::ranges::rotate(polygon, first);
    if (orientation < 0)
    {
        std::reverse(polygon.begin() + 1, polygon.end());
    }

    // 同じ向きに連続する辺をまとめる。先頭は必ず角なので、最後と最初の辺の向きは異なる。
    auto previous_edge = MinkowskiEdge(polygon, 0);
    std::size_t count = 1;
    for (std::size_t edge = 1; edge < polygon.size(); ++edge)
    {
        const auto direction = MinkowskiEdge(polygon, edge);
#ifdef SKIP_RUNTIME_CHECKS
        const int order = -MinkowskiCrossSign(previous_edge, direction);
#else
        const int order = MinkowskiAngleOrder(previous_edge, direction);
        if (order > 0)
        {
            throw std::invalid_argument("minkowski_sum: expected convex boundary order");
        }
#endif
        if (order != 0)
        {
            polygon[count++] = polygon[edge];
        }
        previous_edge = direction;
    }
    polygon.resize(count);
    return polygon;
}
} // namespace detail

inline std::vector<std::pair<std::int64_t, std::int64_t>> minkowski_sum(
    std::span<const std::pair<std::int64_t, std::int64_t>> left,
    std::span<const std::pair<std::int64_t, std::int64_t>> right)
{
    if (left.empty() || right.empty())
    {
        return {};
    }
    const auto a_bounds = detail::MinkowskiGetBounds(left);
    const auto b_bounds = detail::MinkowskiGetBounds(right);
    detail::CheckMinkowskiCoordinateSum(a_bounds.min_x, b_bounds.min_x);
    detail::CheckMinkowskiCoordinateSum(a_bounds.max_x, b_bounds.max_x);
    detail::CheckMinkowskiCoordinateSum(a_bounds.min_y, b_bounds.min_y);
    detail::CheckMinkowskiCoordinateSum(a_bounds.max_y, b_bounds.max_y);
    if (a_bounds.is_point() && b_bounds.is_point())
    {
        return {{left.front().first + right.front().first, left.front().second + right.front().second}};
    }

    const auto a = detail::NormalizeMinkowskiPolygon(left, a_bounds);
    const auto b = detail::NormalizeMinkowskiPolygon(right, b_bounds);
    const auto a_edges = a.size() == 1 ? 0 : a.size();
    const auto b_edges = b.size() == 1 ? 0 : b.size();

    std::vector<detail::MinkowskiPoint> result;
    result.reserve(a_edges + b_edges);
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < a_edges && j < b_edges)
    {
        result.emplace_back(a[i].first + b[j].first, a[i].second + b[j].second);
        // 最初の2辺は [0, π) にある。以降も直前の方向から (0, π] に収まり、外積0なら同じ向き。
        const int cross = detail::MinkowskiCrossSign(detail::MinkowskiEdge(a, i), detail::MinkowskiEdge(b, j));
        i += cross >= 0;
        j += cross <= 0;
    }

    // 先に一周した側は始点に戻り、残りの辺を順にたどる。
    for (; i < a_edges; ++i)
    {
        result.emplace_back(a[i].first + b.front().first, a[i].second + b.front().second);
    }
    for (; j < b_edges; ++j)
    {
        result.emplace_back(a.front().first + b[j].first, a.front().second + b[j].second);
    }
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
