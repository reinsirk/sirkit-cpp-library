// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Interval_Set_Intersections.cpp
// 参考（区間数による平方分割）: https://atcoder.jp/contests/abc365/editorial/10645
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/interval_set_intersections.md
//
// API一覧
// IntervalSetIntersections(n=0,intervals={}): n組の区間集合を作る。未整列、重複、接触、空区間も可。
// Interval{group,left,right}: 0始まりの組番号とint64_tの半開区間[left,right)。left<=right。
// size(), empty(): 組数と組数が0かを返す。length(g): 組gの和集合の長さ。各O(1)。
// length(g,l,r): 組gと[l,r)が重なる長さ。組gの区間数をsとしてO(log(s+2))。
// intersection(a,b): 2組が重なる長さ。各区間数をs,tとしてO(s+t+1)。
// intersections(queries): Query=pair<size_t,size_t>の列に対し、2組が重なる長さを入力順に返す。
// 長さはuint64_t。区間m個の構築はO(n+m log(m+1)+1)時間、O(n+m+1)領域。
// 通常版は組番号の範囲外と逆向きの区間を拒否。SKIP_RUNTIME_CHECKS で検査を省く。
// q件の一括照会はO(n+m√q+q+1)時間、O(n+m+q+1)追加領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_INTERVAL_SET_INTERSECTIONS_DEFINED
#define SIRKIT_INTERVAL_SET_INTERSECTIONS_DEFINED

class IntervalSetIntersections
{
    using Time = std::int64_t;
    using Size = std::size_t;
    using Length = std::uint64_t;
    struct Segment
    {
        Time left, right;
        Length sum;
    };
    using Row = std::span<const Segment>;
    std::vector<Size> offset_;
    std::vector<Segment> parts_;

    static Length difference(Time l, Time r)
    {
        // 両端の符号が違っても、差は 0 以上 2^64 未満。
        return static_cast<Length>(r) - static_cast<Length>(l);
    }

    static void check_range([[maybe_unused]] Time l, [[maybe_unused]] Time r)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (l > r)
        {
            throw std::invalid_argument("left > right");
        }
#endif
    }

    void check([[maybe_unused]] Size g) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (g >= size())
        {
            throw std::out_of_range("group");
        }
#endif
    }

    Row row(Size g) const
    {
        Size end = g + 1 == size() ? parts_.size() : offset_[g + 1];
        return Row(parts_).subspan(offset_[g], end - offset_[g]);
    }

    static Length prefix(Row v, Time t)
    {
        // t より左で始まる区間のうち、最後の区間だけが t をまたぎうる。
        auto it = std::lower_bound(v.begin(), v.end(), t, [](const Segment &x, Time y)
                                   {
                                       return x.left < y;
                                   });
        if (it == v.begin())
        {
            return 0;
        }
        auto &x = *--it;
        return x.sum - difference(std::min(t, x.right), x.right);
    }

    static Length merge(Row a, Row b)
    {
        Length sum = 0;
        Size i = 0, j = 0;
        while (i < a.size() && j < b.size())
        {
            Time l = std::max(a[i].left, b[j].left), r = std::min(a[i].right, b[j].right);
            sum += (l < r) ? difference(l, r) : 0;
            const auto x = a[i].right, y = b[j].right;
            i += x <= y;
            j += y <= x;
        }
        return sum;
    }

    // a の区間数は b 以上。短い側だけを順に読む方が安ければ二分探索する。
    static Length direct(Row a, Row b)
    {
        if (b.empty() || a.front().left >= b.back().right || b.front().left >= a.back().right)
        {
            return 0;
        }
        if (a.data() == b.data())
        {
            return a.back().sum;
        }
        if (b.size() <= a.size() / std::bit_width(a.size()))
        {
            Length sum = 0;
            for (auto x : b)
            {
                sum += prefix(a, x.right) - prefix(a, x.left);
            }
            return sum;
        }
        return merge(a, b);
    }

    // 座標ごとの累積長は、照会元の組が変わるたびに同じ領域へ上書きする。
    struct Timeline
    {
        std::vector<Size> rank;
        std::vector<Length> times, values;
        using Event = std::pair<Length, Size>;

        // 下位から 9 ビットずつ安定に並べる。64 ビットを高々 8 回で処理。
        static void sort_events(std::vector<Event> &events, Length largest)
        {
            constexpr unsigned kBits = 9;
            constexpr Size kBase = Size{1} << kBits;
            std::vector<Event> buffer(events.size());
            for (unsigned shift = 0; largest != 0; shift += kBits, largest >>= kBits)
            {
                std::array<Size, kBase> start{};
                auto digit = [shift](Length t)
                {
                    return static_cast<Size>(t >> shift) & (kBase - 1);
                };
                for (auto e : events)
                {
                    ++start[digit(e.first)];
                }
                Size total = 0;
                for (auto &s : start)
                {
                    Size begin = total;
                    total += s;
                    s = begin;
                }
                for (auto e : events)
                {
                    buffer[start[digit(e.first)]++] = e;
                }
                buffer.swap(events);
            }
        }

        void build(Row parts)
        {
            // 最小の左端を原点にすると符号なしの差をそのまま整列できる。
            Time origin = parts.front().left;
            for (auto p : parts)
            {
                origin = std::min(origin, p.left);
            }
            std::vector<Event> events;
            events.reserve(2 * parts.size());
            Length largest = 0;
            for (auto p : parts)
            {
                events.emplace_back(difference(origin, p.left), events.size());
                events.emplace_back(difference(origin, p.right), events.size());
                largest = std::max(largest, events.back().first);
            }
            sort_events(events, largest);
            rank.resize(events.size());
            times.reserve(events.size());
            for (auto [u, id] : events)
            {
                if (times.empty() || times.back() != u)
                {
                    times.push_back(u);
                }
                rank[id] = times.size() - 1;
            }
            values.resize(times.size());
        }

        void prepare(Size begin, Row a)
        {
            // 区間外では累積長は一定、区間内では時刻と同じだけ増える。
            Size j = 0, k = 2 * begin;
            Length sum = 0;
            for (auto x : a)
            {
                Size l = rank[k++], r = rank[k++];
                std::fill(values.begin() + j, values.begin() + l, sum);
                auto delta = sum - times[l];
                for (Size i = l; i < r; ++i)
                {
                    values[i] = times[i] + delta;
                }
                sum = x.sum;
                j = r;
            }
            std::fill(values.begin() + j, values.end(), sum);
        }

        Length get(Size begin, Size count) const
        {
            Length sum = 0;
            for (Size k = 2 * begin; k < 2 * (begin + count); k += 2)
            {
                sum += values[rank[k + 1]] - values[rank[k]];
            }
            return sum;
        }
    };

public:
    struct Interval
    {
        Size group;
        Time left, right;
    };
    using Query = std::pair<Size, Size>;

    explicit IntervalSetIntersections(Size n = 0, std::span<const Interval> input = {})
        : offset_(n)
    {
        for (auto x : input)
        {
            check(x.group);
            check_range(x.left, x.right);
            offset_[x.group] += x.left < x.right;
        }
        Size count = 0;
        for (auto &p : offset_)
        {
            count += p;
            p = count;
        }
        parts_.resize(count);
        for (Size i = input.size(); i > 0; --i)
        {
            auto x = input[i - 1];
            if (x.left < x.right)
            {
                parts_[--offset_[x.group]] = {x.left, x.right, 0};
            }
        }
        // 前の組を圧縮しても、次の組の開始位置から先は読み終わるまで書き換えない。
        Size out = 0;
        for (Size g = 0; g < n; ++g)
        {
            auto first = offset_[g], last = g + 1 == n ? count : offset_[g + 1];
            offset_[g] = out;
            if (first == last)
            {
                continue;
            }
            auto l = parts_.begin() + first, r = parts_.begin() + last;
            auto less = [](const Segment &a, const Segment &b)
            {
                return a.left < b.left;
            };
            if (!std::is_sorted(l, r, less))
            {
                std::sort(l, r, less);
            }
            Segment cur = *l;
            Length sum = 0;
            for (++l; l != r; ++l)
            {
                if (l->left <= cur.right)
                {
                    cur.right = std::max(cur.right, l->right);
                    continue;
                }
                sum += difference(cur.left, cur.right);
                parts_[out++] = {cur.left, cur.right, sum};
                cur = *l;
            }
            parts_[out++] = {cur.left, cur.right, sum + difference(cur.left, cur.right)};
        }
        parts_.resize(out);
    }

    IntervalSetIntersections(const IntervalSetIntersections &) = default;
    IntervalSetIntersections(IntervalSetIntersections &&) noexcept = default;
    IntervalSetIntersections &operator=(IntervalSetIntersections other) noexcept
    {
        offset_.swap(other.offset_);
        parts_.swap(other.parts_);
        return *this;
    }

    Size size() const noexcept
    {
        return offset_.size();
    }
    bool empty() const noexcept
    {
        return offset_.empty();
    }

    Length length(Size g) const
    {
        check(g);
        auto v = row(g);
        return v.empty() ? 0 : v.back().sum;
    }

    Length length(Size g, Time l, Time r) const
    {
        check(g);
        check_range(l, r);
        auto v = row(g);
        return prefix(v, r) - prefix(v, l);
    }

    Length intersection(Size a, Size b) const
    {
        check(a);
        check(b);
        auto x = row(a), y = row(b);
        if (x.size() < y.size())
        {
            std::swap(x, y);
        }
        return direct(x, y);
    }

    std::vector<Length> intersections(std::span<const Query> queries) const
    {
        Size q = queries.size();
        std::vector<Length> result(q);

        // 小さい照会列や短い区間列は組ごとに並べ替える必要がない。
        constexpr Size kSmall = 8;
        if (q <= kSmall)
        {
            for (Size k = 0; k < q; ++k)
            {
                result[k] = intersection(queries[k].first, queries[k].second);
            }
            return result;
        }
        Size longest = 0;
        for (Size a = 0; a < size(); ++a)
        {
            longest = std::max(longest, row(a).size());
            if (longest > kSmall)
            {
                break;
            }
        }
        if (longest <= kSmall)
        {
            for (Size k = 0; k < q; ++k)
            {
                auto [a, b] = queries[k];
                check(a);
                check(b);
                Row x = row(a), y = row(b);
                if (longest <= 1)
                {
                    if (!x.empty() && !y.empty())
                    {
                        Time l = std::max(x.front().left, y.front().left), r = std::min(x.front().right, y.front().right);
                        result[k] = l < r ? difference(l, r) : 0;
                    }
                }
                else
                {
                    result[k] = merge(x, y);
                }
            }
            return result;
        }
        // 区間数の多い方に照会を割り当てる。同数なら組番号で決める。
        struct Link
        {
            Size other, next;
        };
        struct Group
        {
            Size head, stamp, previous;
        };
        std::vector<Link> links(q);
        std::vector<Group> groups(size(), Group{q, size(), q});
        for (Size i = 0; i < q; ++i)
        {
            auto [a, b] = queries[i];
            check(a);
            check(b);
            auto x = row(a).size(), y = row(b).size();
            if (std::min(x, y) == 0)
            {
                continue;
            }
            if (x < y || (x == y && a > b))
            {
                std::swap(a, b);
            }
            if (a == b || std::max(x, y) <= kSmall)
            {
                result[i] = direct(row(a), row(b));
                continue;
            }
            links[i] = {b, groups[a].head};
            groups[a].head = i;
        }
        Timeline table;
        for (Size a = 0; a < size(); ++a)
        {
            auto head = groups[a].head;
            if (head == q)
            {
                continue;
            }
            Row x = row(a);
            // 相手ごとに直接求める費用を、2 列の走査と二分探索の軽い方で見積もる。
            // 残りの予算を引く形なら、照会数と区間数の積が大きくても桁あふれしない。
            Size w = std::bit_width(x.size());
            Size budget = parts_.size() / 8 + 1;
            // stamp が a なら、相手 b との最初の照会を previous に記録済み。
            Size distinct = 0;
            for (Size i = head; i != q; i = links[i].next)
            {
                Size b = links[i].other;
                auto &g = groups[b];
                if (g.stamp == a)
                {
                    continue;
                }
                g.stamp = a;
                g.previous = i;
                ++distinct;
                Size t = row(b).size();
                Size work = t <= x.size() / w ? t * w : x.size();
                budget -= std::min(work, budget);
            }
            // 全組の端点を走査する費用が見合う場合にだけ、累積長の表を作る。
            bool sweep = distinct >= kSmall && budget == 0;
            if (sweep)
            {
                if (table.rank.empty())
                {
                    table.build(parts_);
                }
                table.prepare(offset_[a], x);
            }
            for (Size i = head; i != q; i = links[i].next)
            {
                Size b = links[i].other;
                auto prev = groups[b].previous;
                if (i != prev)
                {
                    result[i] = result[prev];
                    continue;
                }
                Row y = row(b);
                result[i] = sweep ? table.get(offset_[b], y.size()) : direct(x, y);
            }
        }
        return result;
    }
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
