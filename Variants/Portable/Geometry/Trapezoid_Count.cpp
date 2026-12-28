// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Geometry/Trapezoid_Count.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/trapezoid_count.md
//
// API一覧
// TrapezoidPoint = pair<int32_t,int32_t>。
// count_trapezoids(points): 4点の選び方のうち面積が正の台形と平行四辺形の個数を返す。
// TrapezoidCounts の trapezoids は平行四辺形を含み、parallelograms は平行四辺形だけを数える。
// 相異なる n<=92682 点を渡す。3点以上の共線は可。検査時は重複や個数超過で例外。
// O(1+n^2 log(n+1)) 時間、O(n^2+1) 領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TRAPEZOID_COUNT_DEFINED
#define SIRKIT_TRAPEZOID_COUNT_DEFINED

using TrapezoidPoint = std::pair<std::int32_t, std::int32_t>;

struct TrapezoidCounts
{
    std::uint64_t trapezoids, parallelograms;
};

namespace detail
{
struct TrapezoidCounter
{
    struct Direction
    {
        std::uint64_t dx, dy;
    };
    struct Line
    {
        std::uint32_t root, count;
    };

    std::span<const TrapezoidPoint> points;
    std::vector<Line> lines{};
    std::uint64_t parallel_pairs = 0, equal_pairs = 0;

    // 点番号は辞書順。線分を上位24ビットの分類用キーと、各17ビットの両端点で表す。
    static constexpr int kKeyShift = 40;
    static constexpr int kPointBits = 17;
    static constexpr std::uint32_t kPointMask = (1u << kPointBits) - 1;

    static std::uint32_t from(std::uint64_t segment)
    {
        return static_cast<std::uint32_t>(segment >> kPointBits) & kPointMask;
    }
    static std::uint32_t to(std::uint64_t segment)
    {
        return static_cast<std::uint32_t>(segment) & kPointMask;
    }

    static Direction difference(TrapezoidPoint a, TrapezoidPoint b)
    {
        return {static_cast<std::uint64_t>(static_cast<std::int64_t>(b.first) - a.first),
                static_cast<std::uint64_t>(std::abs(static_cast<std::int64_t>(b.second) - a.second))};
    }
    Direction direction(std::uint64_t segment) const
    {
        return difference(points[from(segment)], points[to(segment)]);
    }

    static std::uint64_t key(TrapezoidPoint a, TrapezoidPoint b)
    {
        const auto [dx, dy] = difference(a, b);
        if (dx == 0)
        {
            return 1;
        }
        // |傾き| の小数部を32ビットずつ取り出す。近い傾きも下位の桁で分散させる。
        const auto high = (dy << 32) / dx;
        const auto low = (((dy << 32) % dx) << 32) / dx;
        const auto hash = (high ^ (low * 0xd1b54a32d192ed03ULL)) * 0x9e3779b97f4a7c15ULL;
        return (static_cast<std::uint64_t>(b.second < a.second) << 23) | (hash >> 41);
    }

    static void sort_segments(std::span<std::uint64_t> &segments, std::span<std::uint64_t> scratch)
    {
        // キーが同じなら始点順を保つ。点数の上限から線分数は2^32未満。
        for (int shift = kKeyShift; shift < 64; shift += 8)
        {
            std::array<std::uint32_t, 256> offsets{};
            for (const auto s : segments)
            {
                ++offsets[(s >> shift) & 255];
            }
            std::uint32_t end = 0;
            for (auto &count : offsets)
            {
                end += count;
                count = end - count;
            }
            for (const auto s : segments)
            {
                scratch[offsets[(s >> shift) & 255]++] = s;
            }
            std::swap(segments, scratch);
        }
    }

    void add_parallel(std::span<std::uint64_t> group)
    {
        // 同じ方向なら、垂直なときは y の差、それ以外は x の差だけで長さを比較できる。
        const auto length = [&](std::uint64_t s)
        {
            const auto [dx, dy] = direction(s);
            return dx == 0 ? dy : dx;
        };
        if (group.size() == 2)
        {
            // 同一直線に3点あれば線分が少なくとも3本できる。
            ++parallel_pairs;
            equal_pairs += length(group[0]) == length(group[1]);
            return;
        }

        for (const auto s : group)
        {
            const auto i = from(s);
            lines[i] = {i, 0};
        }
        std::uint64_t pairs = 0;
        for (std::size_t i = 0; i < group.size(); ++i)
        {
            // 各直線の最初の点から他の全点への線分が、その直線上で先に現れる。
            const auto s = group[i];
            const auto root = lines[from(s)].root;
            lines[to(s)].root = root;
            pairs += i - lines[root].count++;
            group[i] = (length(s) << 32) | root;
        }
        if (pairs == 0)
        {
            return;
        }
        parallel_pairs += pairs;

        // 長さ、直線の順に整列し、同じ長さのうち手前の別の直線にある線分を数える。
        std::sort(group.begin(), group.end());
        std::size_t length_start = 0, line_start = 0;
        for (std::size_t i = 1; i < group.size(); ++i)
        {
            if (group[i] != group[i - 1])
            {
                line_start = i;
                if ((group[i] >> 32) != (group[i - 1] >> 32))
                {
                    length_start = i;
                }
            }
            equal_pairs += line_start - length_start;
        }
    }

    void count_bucket(std::span<std::uint64_t> bucket)
    {
        // キーの最上位ビットで傾きの符号は一致する。差の絶対値の積は64ビットに収まる。
        const auto same = [&](std::uint64_t a, std::uint64_t b)
        {
            const auto u = direction(a), v = direction(b);
            return u.dx * v.dy == u.dy * v.dx;
        };
        if (std::all_of(bucket.begin() + 1, bucket.end(), [&](auto s)
                        {
                            return same(bucket.front(), s);
                        }))
        {
            add_parallel(bucket);
            return;
        }
        if (bucket.size() == 2)
        {
            return;
        }
        // 衝突したときだけ正確な傾きと端点番号で並べ直す。
        std::sort(bucket.begin(), bucket.end(), [&](auto a, auto b)
                  {
                      const auto u = direction(a), v = direction(b);
                      const auto x = u.dx * v.dy, y = u.dy * v.dx;
                      return x == y ? a < b : x < y;
                  });
        while (!bucket.empty())
        {
            std::size_t size = 1;
            while (size < bucket.size() && same(bucket[0], bucket[size]))
            {
                ++size;
            }
            if (size >= 2)
            {
                add_parallel(bucket.first(size));
            }
            bucket = bucket.subspan(size);
        }
    }

    TrapezoidCounts run()
    {
        const auto a = points[0], b = points[1];
        const auto u = difference(a, b);
        if (std::all_of(points.begin() + 2, points.end(), [&](auto c)
                        {
                            const auto v = difference(a, c);
                            return (b.second < a.second) == (c.second < a.second) && u.dx * v.dy == u.dy * v.dx;
                        }))
        {
            return {};
        }

        const auto n = points.size();
        const auto size = static_cast<std::size_t>(static_cast<std::uint64_t>(n) * (n - 1) / 2);
        auto storage = std::make_unique_for_overwrite<std::uint64_t[]>(size);
        std::span segments(storage.get(), size);
        std::size_t pos = 0;
        for (std::size_t i = 0; i < n; ++i)
        {
            for (std::size_t j = i + 1; j < n; ++j)
            {
                segments[pos++] = (key(points[i], points[j]) << kKeyShift) |
                                  (static_cast<std::uint64_t>(i) << kPointBits) | j;
            }
        }
        std::unique_ptr<std::uint64_t[]> scratch;
        if (size < 1024)
        {
            std::sort(segments.begin(), segments.end());
        }
        else
        {
            scratch = std::make_unique_for_overwrite<std::uint64_t[]>(size);
            sort_segments(segments, {scratch.get(), size});
        }

        lines.resize(n);
        while (!segments.empty())
        {
            std::size_t count = 1;
            while (count < segments.size() && (segments[count] >> kKeyShift) == (segments[0] >> kKeyShift))
            {
                ++count;
            }
            if (count >= 2)
            {
                count_bucket(segments.first(count));
            }
            segments = segments.subspan(count);
        }
        // 平行四辺形だけが、長さの等しい平行な対辺を2組持つ。
        const auto parallelograms = equal_pairs / 2;
        return {parallel_pairs - parallelograms, parallelograms};
    }
};
} // namespace detail

[[nodiscard]] inline TrapezoidCounts count_trapezoids(std::span<const TrapezoidPoint> points)
{
#ifndef SKIP_RUNTIME_CHECKS
    // 辺候補は2^32本未満とし、その任意の2本を選ぶ組もuint64_tに収める。
    constexpr std::size_t kMaxPoints = 92682;
    if (points.size() > kMaxPoints)
    {
        throw std::length_error("count_trapezoids: too many points");
    }
#endif
    std::vector<TrapezoidPoint> vertices(points.begin(), points.end());
    std::sort(vertices.begin(), vertices.end());
#ifndef SKIP_RUNTIME_CHECKS
    if (std::adjacent_find(vertices.begin(), vertices.end()) != vertices.end())
    {
        throw std::invalid_argument("count_trapezoids: points must be distinct");
    }
#endif
    if (vertices.size() < 4)
    {
        return {};
    }

    return detail::TrapezoidCounter{vertices}.run();
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
