// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Geometry/Static_Cuboid_Sum.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/static_cuboid_sum.md
//
// API一覧
// StaticCuboidSumPoint{x,y,z,weight}: 3 次元の重み付き点。座標・重みは符号付き 64 ビット整数。重複も加算。
// StaticCuboidSumQuery{lower,upper}: 配列 {x,y,z} で指定する直方体。各軸で lower を含み upper を含まない。
// static_cuboid_sum(points,queries): 各直方体内の重みの和を照会順に返す。空の直方体は 0。
// 総和を 2^64 で割った余りに対応する符号付き 64 ビット整数を返す。通常版は逆転した範囲を invalid_argument で拒否。
// 点 N 個、照会 Q 個に対して O(1+(N+Q) log²(N+Q+2)) 時間、O(1+N+Q) 追加領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_STATIC_CUBOID_SUM_DEFINED
#define SIRKIT_STATIC_CUBOID_SUM_DEFINED

struct StaticCuboidSumPoint
{
    std::int64_t x, y, z, weight;
};

struct StaticCuboidSumQuery
{
    std::array<std::int64_t, 3> lower;
    std::array<std::int64_t, 3> upper;
};

namespace detail
{
class StaticCuboidSweep
{
    using Value = std::int64_t;
    using Weight = std::uint64_t;
    using Index = std::size_t;

    // x 順の番号と z 座標の順位を持ち、y の昇順で処理する。
    struct Point
    {
        Value y;
        Index x, z;
        Weight weight;
    };
    // x 順の先頭 count 点のうち y 未満の点を集計する。code の最下位ビットが 1 なら引く。
    struct Event
    {
        Value y;
        Index count, code;
    };
    struct Range
    {
        Index first, last;
        Weight value;
    };

    std::vector<Range> ranges_;
    std::vector<Weight> tree_;

    // 長い配列では最小値からの差の上位 11 ビットで分け、各区間の中だけ比較ソートする。
    template <class T, class Key>
    static void Sort(std::vector<T> &v, Key key)
    {
        if (std::ranges::is_sorted(v, {}, key))
        {
            return;
        }
        if (v.size() < 4096)
        {
            std::ranges::sort(v, {}, key);
            return;
        }
        Value low = key(v.front()), high = low;
        for (const auto &e : v)
        {
            low = std::min(low, key(e));
            high = std::max(high, key(e));
        }
        constexpr unsigned kBits = 11;
        constexpr Index kBuckets = Index{1} << kBits;
        const auto width = static_cast<unsigned>(std::bit_width(static_cast<Weight>(high) - static_cast<Weight>(low)));
        const auto shift = width > kBits ? width - kBits : 0;
        const auto bucket = [&](const T &e)
        {
            return (static_cast<Weight>(key(e)) - static_cast<Weight>(low)) >> shift;
        };
        std::array<Index, kBuckets> end{};
        for (const auto &e : v)
        {
            ++end[bucket(e)];
        }
        Index total = 0;
        for (auto &pos : end)
        {
            const auto count = pos;
            pos = total;
            total += count;
        }
        std::vector<T> buffer(v.size());
        for (const auto &e : v)
        {
            buffer[end[bucket(e)]++] = e;
        }
        v.swap(buffer);
        Index first = 0;
        for (auto last : end)
        {
            std::ranges::sort(v.begin() + first, v.begin() + last, {}, key);
            first = last;
        }
    }

    // 負の座標を含むときも、最小値からの差を符号なしで求める。
    class Ranks
    {
        std::span<const Value> keys_;
        std::vector<Index> cuts_;
        unsigned shift_;

        [[nodiscard]] Index Bucket(Value key) const
        {
            return static_cast<Index>((static_cast<Weight>(key) - static_cast<Weight>(keys_.front())) >> shift_);
        }

    public:
        explicit Ranks(std::span<const Value> keys)
            : keys_(keys)
        {
            const auto span = static_cast<Weight>(keys.back()) - static_cast<Weight>(keys.front());
            const auto bits = static_cast<unsigned>(std::bit_width(span));
            const auto used = std::min(bits, 1u + static_cast<unsigned>(std::bit_width(keys.size() / 64)));
            shift_ = bits - used;
            cuts_.resize((Index{1} << used) + 1);
            for (auto x : keys)
            {
                ++cuts_[Bucket(x) + 1];
            }
            for (Index i = 1; i < cuts_.size(); ++i)
            {
                cuts_[i] += cuts_[i - 1];
            }
        }

        [[nodiscard]] Index Lower(Value bound) const
        {
            if (bound <= keys_.front())
            {
                return 0;
            }
            if (bound > keys_.back())
            {
                return keys_.size();
            }
            const auto bucket = Bucket(bound);
            Index first = cuts_[bucket];
            const auto length = cuts_[bucket + 1] - first;
            // 左半分を選ぶ場合も、次の候補数を切り上げにそろえる。
            for (auto n = length; n > 1; n = (n + 1) / 2)
            {
                const auto half = n / 2;
                first += keys_[first + half - 1] < bound ? half : 0;
            }
            return first + (length != 0 && keys_[first] < bound);
        }
    };

    void Add(const Event &e, Weight sum)
    {
        ranges_[e.code / 2].value += (e.code & 1) ? 0 - sum : sum;
    }

    [[nodiscard]] Weight Prefix(Index count) const
    {
        Weight total = 0;
        for (; count; count &= count - 1)
        {
            total += tree_[count - 1];
        }
        return total;
    }

    // 両方とも y 順なので、次の境界より小さい点だけを順に追加できる。
    void Sweep(std::span<const Point> points, std::span<const Event> events)
    {
        Index cursor = 0;
        for (const auto &e : events)
        {
            while (cursor < points.size() && points[cursor].y < e.y)
            {
                const auto &p = points[cursor++];
                for (Index i = p.z; i < tree_.size(); i |= i + 1)
                {
                    tree_[i] += p.weight;
                }
            }
            const auto &z = ranges_[e.code / 2];
            Add(e, Prefix(z.last) - Prefix(z.first));
        }
        // 全体を消すのは、配列長が更新した点数の定数倍に収まるときだけ。
        if (cursor > tree_.size() / 32)
        {
            std::fill(tree_.begin(), tree_.end(), 0);
        }
        else
        {
            for (Index j = 0; j < cursor; ++j)
            {
                for (auto i = points[j].z; i < tree_.size(); i |= i + 1)
                {
                    tree_[i] = 0;
                }
            }
        }
    }

    void Divide(Index first, std::span<Point> points, std::span<Event> queries,
                std::span<Point> next_points, std::span<Event> next_queries)
    {
        if (queries.empty() || points.front().y >= queries.back().y)
        {
            return;
        }
        if (points.size() <= kBlock)
        {
            for (const auto &e : queries)
            {
                const auto &z = ranges_[e.code / 2];
                Weight sum = 0;
                for (const auto &p : points)
                {
                    if (p.y >= e.y)
                    {
                        break;
                    }
                    if (p.x < e.count && z.first <= p.z && p.z < z.last)
                    {
                        sum += p.weight;
                    }
                }
                Add(e, sum);
            }
            return;
        }
        // x 順の中央で分割する。各半分では y 順を保ち、子の呼び出しで配列を交換する。
        const auto half = points.size() / 2, middle = first + half;
        const auto left = [middle](const Event &e)
        {
            return e.count <= middle;
        };
        const auto k = static_cast<Index>(std::ranges::count_if(queries, left));
        std::partition_copy(points.begin(), points.end(), next_points.begin(), next_points.begin() + half,
                            [middle](const Point &p)
                            {
                                return p.x < middle;
                            });
        std::partition_copy(queries.begin(), queries.end(), next_queries.begin(), next_queries.begin() + k, left);
        Sweep(next_points.first(half), next_queries.subspan(k));
        Divide(first, next_points.first(half), next_queries.first(k), points.first(half), queries.first(k));
        Divide(middle, next_points.subspan(half), next_queries.subspan(k), points.subspan(half), queries.subspan(k));
    }

public:
    static constexpr Index kBlock = 16;

    void Run(std::span<const StaticCuboidSumPoint> points, std::span<const StaticCuboidSumQuery> queries,
             const StaticCuboidSumQuery &bounds, Index nonempty, std::vector<Value> &answer)
    {
        std::vector<Point> data;
        std::vector<Event> events;
        {
            std::vector<StaticCuboidSumPoint> ordered;
            ordered.reserve(points.size());
            std::vector<Value> zs;
            zs.reserve(points.size());
            Value low = std::numeric_limits<Value>::max(), high = std::numeric_limits<Value>::min();
            Weight total = 0;
            const auto &[a, b] = bounds;
            for (auto p : points)
            {
                if (!p.weight || p.x < a[0] || p.x >= b[0] || p.y < a[1] || p.y >= b[1] || p.z < a[2] || p.z >= b[2])
                {
                    continue;
                }
                total += static_cast<Weight>(p.weight);
                ordered.push_back(p);
                zs.push_back(p.z);
                low = std::min(low, p.y);
                high = std::max(high, p.y);
            }
            if (ordered.empty())
            {
                return;
            }
            Sort(ordered, [](const auto &p)
                 {
                     return p.x;
                 });
            Sort(zs, [](Value z)
                 {
                     return z;
                 });
            zs.erase(std::unique(zs.begin(), zs.end()), zs.end());
            std::vector<Value> xs;
            xs.reserve(ordered.size());
            for (auto &p : ordered)
            {
                xs.push_back(p.x);
            }
            const Ranks x(xs), z(zs);
            ranges_.resize(queries.size());
            std::vector<Index> starts(queries.size());
            Index extra = 0;
            events.reserve(4 * nonempty);
            // y の境界を整列する時点では x の上端だけを入れる。
            for (Index i = 0; i < queries.size(); ++i)
            {
                const auto &[l, r] = queries[i];
                if (l[0] >= r[0] || l[1] >= r[1] || l[2] >= r[2] || r[1] <= low || high < l[1])
                {
                    continue;
                }
                const auto begin = x.Lower(l[0]), end = x.Lower(r[0]);
                if (begin == end)
                {
                    continue;
                }
                const auto lower = z.Lower(l[2]), upper = z.Lower(r[2]);
                if (lower == upper)
                {
                    continue;
                }
                if (begin == 0 && end == ordered.size() && l[1] <= low && high < r[1] && lower == 0 && upper == zs.size())
                {
                    ranges_[i].value = total;
                    continue;
                }
                ranges_[i] = {lower, upper, 0};
                starts[i] = begin;
                events.push_back({r[1], end, 2 * i});
                if (l[1] > low)
                {
                    events.push_back({l[1], end, 2 * i + 1});
                }
                if (begin != 0)
                {
                    extra += 1 + (l[1] > low);
                }
            }
            if (!events.empty())
            {
                Sort(events, [](const auto &e)
                     {
                         return e.y;
                     });
                // 同じ y のすぐ隣に符号を反転した x の下端を挿入する。
                if (extra)
                {
                    const auto stop = events.size();
                    auto cursor = stop + extra;
                    events.resize(cursor);
                    for (auto i = stop; i-- > 0;)
                    {
                        const auto e = events[i];
                        const auto begin = starts[e.code / 2];
                        events[--cursor] = e;
                        if (begin)
                        {
                            events[--cursor] = {e.y, begin, e.code ^ 1};
                        }
                    }
                }
                data.reserve(ordered.size());
                for (auto p : ordered)
                {
                    data.push_back({p.y, data.size(), z.Lower(p.z), static_cast<Weight>(p.weight)});
                }
                tree_.resize(zs.size());
            }
        }
        if (!events.empty())
        {
            Sort(data, [](const auto &p)
                 {
                     return p.y;
                 });
            std::vector<Point> next_points(data.size());
            std::vector<Event> next_events(events.size());
            Divide(0, data, events, next_points, next_events);
        }
        for (Index i = 0; i < answer.size(); ++i)
        {
            answer[i] = static_cast<Value>(ranges_[i].value);
        }
    }
};
}

inline std::vector<std::int64_t> static_cuboid_sum(std::span<const StaticCuboidSumPoint> points,
                                                   std::span<const StaticCuboidSumQuery> queries)
{
    constexpr auto kLow = std::numeric_limits<std::int64_t>::min();
    constexpr auto kHigh = std::numeric_limits<std::int64_t>::max();
    StaticCuboidSumQuery bounds{{kHigh, kHigh, kHigh}, {kLow, kLow, kLow}};
    std::size_t nonempty = 0;
    for (const auto &[lower, upper] : queries)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (lower[0] > upper[0] || lower[1] > upper[1] || lower[2] > upper[2])
        {
            throw std::invalid_argument("static_cuboid_sum: reversed box");
        }
#endif
        if (lower[0] < upper[0] && lower[1] < upper[1] && lower[2] < upper[2])
        {
            ++nonempty;
            for (unsigned i = 0; i < 3; ++i)
            {
                bounds.lower[i] = std::min(bounds.lower[i], lower[i]);
                bounds.upper[i] = std::max(bounds.upper[i], upper[i]);
            }
        }
    }
    std::vector<std::int64_t> answer(queries.size());
    if (!nonempty || points.empty())
    {
        return answer;
    }
    if (std::min(nonempty, points.size()) <= detail::StaticCuboidSweep::kBlock)
    {
        for (std::size_t i = 0; i < queries.size(); ++i)
        {
            const auto &[a, b] = queries[i];
            if (a[0] >= b[0] || a[1] >= b[1] || a[2] >= b[2])
            {
                continue;
            }
            std::uint64_t value = 0;
            for (auto p : points)
            {
                if (a[0] <= p.x && p.x < b[0] && a[1] <= p.y && p.y < b[1] && a[2] <= p.z && p.z < b[2])
                {
                    value += static_cast<std::uint64_t>(p.weight);
                }
            }
            answer[i] = static_cast<std::int64_t>(value);
        }
    }
    else
    {
        detail::StaticCuboidSweep().Run(points, queries, bounds, nonempty, answer);
    }
    return answer;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
