// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace
{
using Point = sirkit::geo::Point<std::int32_t, std::int64_t>;

auto diameter_filter(std::span<const Point> points)
{
    // 座標は ±10^9 以内なので和と差は int32_t、二乗距離は int64_t に収まる。
    auto xmin = points.front().x, xmax = xmin;
    auto ymin = points.front().y, ymax = ymin;
    auto lo = points.front(), hi = lo, left = lo, right = lo;
    for (auto p : points)
    {
        xmin = std::min(xmin, p.x);
        xmax = std::max(xmax, p.x);
        ymin = std::min(ymin, p.y);
        ymax = std::max(ymax, p.y);
        if (p.x + p.y < lo.x + lo.y)
        {
            lo = p;
        }
        if (p.x + p.y > hi.x + hi.y)
        {
            hi = p;
        }
        if (p.x - p.y < left.x - left.y)
        {
            left = p;
        }
        if (p.x - p.y > right.x - right.y)
        {
            right = p;
        }
    }
    // x+y と x-y の両端の距離、外接矩形の幅と高さは、すべて直径の下界になる。
    // 外接矩形の最遠の角までの距離の二乗がこの値未満の点は、最遠点対に含まれない。
    const std::int64_t width = xmax - xmin, height = ymax - ymin;
    const auto lower = std::max({lo.dist2(hi), left.dist2(right), width * width, height * height});
    return [=](Point p)
    {
        const std::int64_t dx = std::max(p.x - xmin, xmax - p.x);
        const std::int64_t dy = std::max(p.y - ymin, ymax - p.y);
        return dx * dx + dy * dy >= lower;
    };
}

std::vector<Point> diameter_candidates(const std::vector<Point> &points, std::vector<Point> candidates)
{
    candidates.clear();
    // 先頭と末尾が一致する場合は、全点一致も考えて直接凸包を作る。
    if (points.size() < 8 || points.front() == points.back())
    {
        candidates.assign(points.begin(), points.end());
        return candidates;
    }
    if (points.size() >= 128)
    {
        // 円周上の点など、候補があまり減らないときも絞り込みを省く。
        // 標本は処理を選ぶためだけに使う。実際の絞り込みでは全点で上下界を計算する。
        std::array<Point, 32> sample;
        for (std::size_t j = 0; j < sample.size(); ++j)
        {
            sample[j] = points[points.size() * (2 * j + 1) / (2 * sample.size())];
        }
        if (std::count_if(sample.begin(), sample.end(), diameter_filter(sample)) >= 16)
        {
            candidates.assign(points.begin(), points.end());
            return candidates;
        }
    }
    else
    {
        // 小さな点集合では、先頭付近で x が最小の点から始まる列や降順を標本で見分ける。
        // 凸包順の列などを期待して絞り込みを省く。先頭 3 点が一直線なら絞り込みを試す。
        // 順序を保証する判定には使わず、どちらの場合も全点を調べる。
        const auto a = points[0], b = points[1], c = points[2];
        if (((a.x <= b.x && a.x <= c.x && a.x <= points[3].x) || (a.x >= b.x && b.x >= c.x))
            && (b - a).cross(c - a) != 0)
        {
            candidates.assign(points.begin(), points.end());
            return candidates;
        }
    }
    const auto keep = diameter_filter(points);

    candidates.reserve(points.size());
    for (auto p : points)
    {
        if (keep(p))
        {
            candidates.push_back(p);
        }
    }
    return candidates;
}

// 凸包上の最遠点対を、入力順の添字に戻す。
void write_diameter(std::span<const Point> points, std::span<const Point> hull)
{
    const auto pair = sirkit::geo::convex_polygon_view(hull).diameter().value();
    if (pair.squared_distance == 0)
    {
        verify_out << "0 1\n";
        return;
    }
    if (points.data() == hull.data())
    {
        verify_out << pair.first << ' ' << pair.second << '\n';
        return;
    }
    auto i = std::find(points.begin(), points.end(), hull[pair.first]) - points.begin();
    auto j = std::find(points.begin(), points.end(), hull[pair.second]) - points.begin();
    if (i > j)
    {
        std::swap(i, j);
    }
    verify_out << i << ' ' << j << '\n';
}
} // namespace

int main()
{
    int tests{};
    verify_in >> tests;
    std::vector<Point> points, work;
    while (tests-- != 0)
    {
        int n{};
        verify_in >> n;
        points.resize(n);
        for (auto &p : points)
        {
            verify_in >> p.x >> p.y;
        }
        if (n == 2)
        {
            // 2 点なら、同じ位置のときだけ 1 点に縮めれば入力自体が凸包になる。
            const std::span<const Point> hull(points);
            write_diameter(points, points.front() == points.back() ? hull.first(1) : hull);
            continue;
        }
        if (n <= 8)
        {
            // 少数の点は作業領域を次の点集合に使い回し、並べ替えてから凸包を作る。
            work.resize(points.size());
            for (int i = 0; i < n; ++i)
            {
                const auto p = points[i];
                int j = i;
                while (j > 0 && p < work[j - 1])
                {
                    work[j] = work[j - 1];
                    --j;
                }
                work[j] = p;
            }
            work = sirkit::convex_hull_sorted(std::move(work));
            write_diameter(points, work);
            continue;
        }
        work = sirkit::geo::convex_hull(diameter_candidates(points, std::move(work)));
        write_diameter(points, work);
    }
}
