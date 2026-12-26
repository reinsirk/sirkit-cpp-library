#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#ifndef SIRKIT_RECTANGLE_LIS_DEFINED
#define SIRKIT_RECTANGLE_LIS_DEFINED

struct RectangleLISQuery
{
    std::size_t left = 0, right = 0;
    std::int64_t minimum = std::numeric_limits<std::int64_t>::min();
    std::int64_t maximum = std::numeric_limits<std::int64_t>::max();
};

namespace detail
{
inline void check_rectangle_lis_size(std::size_t size, std::size_t limit)
{
    if (size > limit)
    {
        throw std::length_error("rectangle_lis_lengths: index space exhausted");
    }
}

class RectangleLisSweep
{
    using Id = std::uint32_t;
    static constexpr Id kBits = std::numeric_limits<Id>::digits;

    // 値の上限を上げたときに長さが 1 増える位置を記録する。
    // 最下段では節点番号をそのままビット集合とする。内部節点は左右の子と 1 の総数。
    struct Node
    {
        Id low, high, count;
    };
    // 参照は追加後も有効。拡張時に古い節点をコピーせず、右側の照会用の末尾も再利用する。
    static constexpr std::size_t kPage = 4096;
    std::vector<std::unique_ptr<Node[]>> pages_;
    Id used_ = 0;

    const Node &node(Id root) const
    {
        return pages_[root / kPage][root % kPage];
    }

    Id store(const Node &x)
    {
        if (used_ == pages_.size() * kPage)
        {
            check_rectangle_lis_size(used_, std::numeric_limits<Id>::max() - kPage);
            pages_.push_back(std::make_unique_for_overwrite<Node[]>(kPage));
        }
        pages_[used_ / kPage][used_ % kPage] = x;
        return used_++;
    }

    // 値域の各区間で、左右の木が同じだった直近の組を再利用する。
    struct Match
    {
        Id a, b, length;
    };
    struct Recent
    {
        std::array<Match, 4> pairs{};
        unsigned next = 0;
    };
    std::vector<Recent> cache_;
    bool tiered_ = false;
    Id stable_ = 0;
    const Id width_;
    // 外側は先頭値の区間木。各節点に、その区間で始まる列のジャンプ位置の木を持つ。
    std::vector<Id> starts_;

    Id mass(Id root, Id width) const
    {
        return width == kBits ? static_cast<Id>(std::popcount(root)) : node(root).count;
    }

    Id link(Id low, Id high, Id half)
    {
        return store({low, high, mass(low, half) + mass(high, half)});
    }

    // 小さい先頭値の組 a と、大きい先頭値の組 b の最大値を結合する。
    // lead はこの区間より前での a のリード。b が初めて厳密に勝つ所だけを探す。
    Id splice(Id a, Id b, Id width, Id lead = 0)
    {
        if (b == 0)
        {
            return a;
        }
        if (a == 0 && lead == 0)
        {
            return b;
        }
        if (mass(b, width) <= lead + mass(a, width))
        {
            return a;
        }
        if (width == kBits)
        {
            Id left = 0, right = kBits;
            while (right - left > 1)
            {
                const auto mid = (left + right) / 2;
                const auto mask = (Id{1} << mid) - 1;
                if (static_cast<Id>(std::popcount(b & mask)) > lead + std::popcount(a & mask))
                {
                    right = mid;
                }
                else
                {
                    left = mid;
                }
            }
            const auto mask = (Id{1} << left) - 1;
            return (a & mask) | (b & ~mask);
        }
        const auto half = width / 2;
        const auto &x = node(a), &y = node(b);
        const auto p = lead + mass(x.low, half), q = mass(y.low, half);
        if (p < q)
        {
            const auto low = splice(x.low, y.low, half, lead);
            return low == y.low ? b : link(low, y.high, half);
        }
        const auto high = splice(x.high, y.high, half, p - q);
        return x.low == y.low && high == y.high ? b : link(x.low, high, half);
    }

    Id add_first(Id root, Id width, Id pos)
    {
        if (width == kBits)
        {
            return root | (Id{1} << pos);
        }
        const auto half = width / 2;
        const auto &x = node(root);
        if (pos < half)
        {
            return link(add_first(x.low, half, pos), x.high, half);
        }
        return link(x.low, add_first(x.high, half, pos - half), half);
    }

    Id prefix(Id root, Id width, Id cap)
    {
        if (root == 0 || cap == width)
        {
            return root;
        }
        if (width == kBits)
        {
            return root & ((Id{1} << cap) - 1);
        }
        const auto half = width / 2;
        const auto &x = node(root);
        if (cap <= half)
        {
            const auto low = prefix(x.low, half, cap);
            if (low == 0)
            {
                return 0;
            }
            return low == x.low && x.high == 0 ? root : link(low, 0, half);
        }
        const auto high = prefix(x.high, half, cap - half);
        return high == x.high ? root : link(x.low, high, half);
    }

    // [floor,width_) を覆う節点を、値の小さい側から順にたどる。
    Id gather(Id floor)
    {
        Id root = 0;
        for (Id i = width_ + floor; i < 2 * width_; i += i & -i)
        {
            root = splice(root, starts_[i >> std::countr_zero(i)], width_);
        }
        return root;
    }

    // 同じ先頭値なら、後ろの出現位置から選べた列はすべてここからも選べる。
    void prepend(Id z)
    {
        Id i = width_ + z;
        starts_[i] = add_first(gather(z + 1), width_, z);
        for (i >>= 1; i != 0; i >>= 1)
        {
            starts_[i] = splice(starts_[2 * i], starts_[2 * i + 1], width_);
        }
    }

    // 長い列では各段に width_/32 枠を割り当て、各区間で幅に比例する数の枠を使う。
    // 同じ枠でも節点番号を両方照合するので、衝突が答えに影響することはない。
    Id cache_index(Id a, Id b, Id width, Id cell) const
    {
        const Id level = std::bit_width(cell) - 1;
        const Id offset = cell * width - width_;
        const Id mix = (a * 0x9e3779b9u) ^ (b * 0x6a09e667u);
        const auto slot = (std::uint64_t{mix} * (width / kBits)) >> 32;
        return level * (width_ / kBits) + offset / kBits + static_cast<Id>(slot);
    }

    // 分割値より小さい左のジャンプ数と、それ以上の右のジャンプ数の和を最大化する。
    // b は両軸を反転しているため、上位ビットから順に見る。
    Id cross(Id a, Id b, Id width, Id cell = 1)
    {
        if (a == 0 || b == 0)
        {
            return mass(a != 0 ? a : b, width);
        }
        Id best = std::max(mass(a, width), mass(b, width));
        if (width == kBits)
        {
            Id score = std::popcount(b);
            while (a != 0 && b != 0)
            {
                if (std::countr_zero(a) < std::countl_zero(b))
                {
                    a &= a - 1;
                    best = std::max(best, ++score);
                }
                else
                {
                    b ^= std::bit_floor(b); // 同値では右を先に落とし、重複を防ぐ。
                    --score;
                }
            }
            return best;
        }
        const bool keep = width >= 128 && best >= 32 && b < stable_;
        Id index = cell;
        if (keep && tiered_)
        {
            index = cache_index(a, b, width, cell);
        }
        if (keep)
        {
            for (const auto &saved : cache_[index].pairs)
            {
                if (saved.a == a && saved.b == b)
                {
                    return saved.length;
                }
            }
        }
        const auto half = width / 2;
        const auto &x = node(a), &y = node(b);
        const auto p = mass(x.low, half), q = mass(y.low, half);
        best = std::max(best, p + q);
        if (p + y.count > best) // 左半分で分割するなら左は最大 p 個。
        {
            best = std::max(best, cross(x.low, y.high, half, cell * 2) + q);
        }
        if (q + x.count > best)
        {
            best = std::max(best, cross(x.high, y.low, half, cell * 2 + 1) + p);
        }
        if (keep)
        {
            auto &slot = cache_[index];
            slot.pairs[slot.next++ % slot.pairs.size()] = {a, b, best};
        }
        return best;
    }

public:
    explicit RectangleLisSweep(Id n)
        : width_(std::bit_ceil(std::max(n, kBits))), starts_(2 * width_)
    {
        store({0, 0, 0});
    }

    struct Item
    {
        std::size_t id;
        Id left, right, low, high, profile;
    };

    void run(std::span<const Id> ranks, Id mid, std::vector<Item> &items, std::span<std::size_t> answers)
    {
        Id pos = mid;
        if (mid != 0)
        {
            std::sort(items.begin(), items.end(), [](const Item &a, const Item &b)
                      { return a.left > b.left; });
            for (auto &item : items)
            {
                while (pos > item.left)
                {
                    --pos;
                    if (pos + 1 == mid || ranks[pos] != ranks[pos + 1])
                    {
                        prepend(ranks[pos]);
                    }
                }
                const auto mark = used_;
                item.profile = prefix(gather(item.low), width_, item.high);
                if (mid == ranks.size())
                {
                    answers[item.id] = mass(item.profile, width_);
                    used_ = mark;
                }
            }
        }
        if (mid == ranks.size())
        {
            return;
        }
        std::fill(starts_.begin(), starts_.end(), 0);
        const auto threshold = std::clamp<Id>(width_ / 256, 128, 512);
        tiered_ = std::any_of(items.begin(), items.end(), [&](const Item &item)
                              { return mass(item.profile, width_) >= threshold; });
        const auto levels = std::bit_width(width_ / 128);
        cache_.resize(tiered_ ? levels * (width_ / kBits) : width_ / 64);
        std::sort(items.begin(), items.end(), [](const Item &a, const Item &b)
                  { return a.right != b.right ? a.right < b.right : a.high < b.high; });
        pos = mid;
        for (const auto &item : items)
        {
            while (pos < item.right)
            {
                if (pos == mid || ranks[pos] != ranks[pos - 1])
                {
                    prepend(width_ - 1 - ranks[pos]);
                }
                ++pos;
            }
            stable_ = used_; // 右の照会で一時的に使う節点番号は保存しない。
            const auto other = prefix(gather(width_ - item.high), width_, width_ - item.low);
            answers[item.id] = cross(item.profile, other, width_);
            used_ = stable_;
        }
    }
};

class RectangleLisBatch
{
    using Id = std::size_t;
    std::span<const std::int64_t> values_;
    std::span<const RectangleLISQuery> queries_;
    std::span<Id> answers_;

    static void extend(std::vector<std::int64_t> &tails, std::int64_t x)
    {
        if (tails.empty() || x > tails.back())
        {
            tails.push_back(x);
        }
        else
        {
            *std::lower_bound(tails.begin(), tails.end(), x) = x;
        }
    }

    // 左端と下限が同じなら、右端まで走査した時点で末尾最小値が上限以下の長さを数える。
    void from_left(std::span<Id> ids) const
    {
        std::sort(ids.begin(), ids.end(), [&](Id i, Id j)
                  { return queries_[i].right < queries_[j].right; });
        const auto &first = queries_[ids.front()];
        Id pos = first.left;
        std::vector<std::int64_t> tails;
        for (const auto i : ids)
        {
            const auto &q = queries_[i];
            while (pos < q.right)
            {
                const auto x = values_[pos++];
                if (x >= first.minimum)
                {
                    extend(tails, x);
                }
            }
            answers_[i] = static_cast<Id>(std::upper_bound(tails.begin(), tails.end(), q.maximum) - tails.begin());
        }
    }

    // 値域が共通なら、一度だけ要素を絞って静的区間 LIS に渡す。
    void fixed_band(std::span<Id> ids) const
    {
        const auto &band = queries_[ids.front()];
        std::vector<std::pair<Id, Id>> ranges;
        ranges.reserve(ids.size());
        std::vector<std::int64_t> filtered;
        std::vector<Id> prefix;
        if (band.minimum != std::numeric_limits<std::int64_t>::min() ||
            band.maximum != std::numeric_limits<std::int64_t>::max())
        {
            prefix.resize(values_.size() + 1);
            filtered.reserve(values_.size());
            for (Id j = 0; j < values_.size(); ++j)
            {
                if (band.minimum <= values_[j] && values_[j] <= band.maximum)
                {
                    filtered.push_back(values_[j]);
                }
                prefix[j + 1] = filtered.size();
            }
        }
        for (const auto i : ids)
        {
            const auto &q = queries_[i];
            if (prefix.empty())
            {
                ranges.emplace_back(q.left, q.right);
            }
            else
            {
                ranges.emplace_back(prefix[q.left], prefix[q.right]);
            }
        }
        const auto input = prefix.empty() ? values_ : std::span<const std::int64_t>(filtered);
        const auto result = static_range_lis_lengths(input, ranges);
        for (Id i = 0; i < ids.size(); ++i)
        {
            answers_[ids[i]] = result[i];
        }
    }

    template <class Same>
    bool few_groups(std::span<Id> ids, Same same, void (RectangleLisBatch::*run)(std::span<Id>) const) const
    {
        std::array<Id, 4> representatives{};
        Id count = 0;
        for (const auto i : ids)
        {
            Id j = 0;
            while (j < count && !same(queries_[i], queries_[representatives[j]]))
            {
                ++j;
            }
            if (j == count)
            {
                if (count == representatives.size())
                {
                    return false;
                }
                representatives[count++] = i;
            }
        }
        for (Id j = 0; j < count; ++j)
        {
            const auto matches = [&](Id i)
            {
                return same(queries_[i], queries_[representatives[j]]);
            };
            const auto end = j + 1 == count ? ids.end() : std::partition(ids.begin(), ids.end(), matches);
            (this->*run)({ids.begin(), end});
            ids = {end, ids.end()};
        }
        return true;
    }

    // 単調列では範囲に入る値が連続する。昇順なら異なる値の数、降順なら高々 1。
    bool monotone(std::span<const Id> ids) const
    {
        if (std::is_sorted(values_.begin(), values_.end()))
        {
            std::vector<Id> run(values_.size());
            for (Id i = 1; i < values_.size(); ++i)
            {
                run[i] = run[i - 1] + (values_[i - 1] != values_[i]);
            }
            for (const auto i : ids)
            {
                const auto &q = queries_[i];
                const auto end = values_.begin() + q.right;
                const auto lo = std::lower_bound(values_.begin() + q.left, end, q.minimum);
                const auto hi = std::upper_bound(lo, end, q.maximum);
                if (lo != hi)
                {
                    answers_[i] = run[hi - values_.begin() - 1] + 1 - run[lo - values_.begin()];
                }
            }
            return true;
        }
        if (!std::is_sorted(values_.begin(), values_.end(), std::greater<>{}))
        {
            return false;
        }
        for (const auto i : ids)
        {
            const auto &q = queries_[i];
            const auto end = values_.begin() + q.right;
            const auto lo = std::lower_bound(values_.begin() + q.left, end, q.maximum, std::greater<>{});
            answers_[i] = lo != end && *lo >= q.minimum;
        }
        return true;
    }

    void direct(std::span<const Id> ids) const
    {
        std::vector<std::int64_t> tails;
        for (const auto i : ids)
        {
            tails.clear();
            const auto &q = queries_[i];
            for (auto j = q.left; j < q.right; ++j)
            {
                const auto x = values_[j];
                if (x < q.minimum || x > q.maximum)
                {
                    continue;
                }
                extend(tails, x);
            }
            answers_[i] = tails.size();
        }
    }

    void crossing(Id mid, std::span<const Id> ids) const
    {
        if (ids.size() <= 64)
        {
            direct(ids);
            return;
        }
        Id begin = mid, end = mid;
        for (const auto i : ids)
        {
            begin = std::min(begin, queries_[i].left);
            end = std::max(end, queries_[i].right);
        }
        const auto n = end - begin;
        using Rank = std::uint32_t;
        const auto values = values_.subspan(begin, n);
        std::vector<Rank> order(n), ranks(n);
        std::iota(order.begin(), order.end(), 0u);
        std::sort(order.begin(), order.end(), [&](Rank i, Rank j)
                  { return values[i] < values[j]; });
        std::vector<std::int64_t> keys;
        keys.reserve(n);
        for (const auto j : order)
        {
            if (keys.empty() || values[j] != keys.back())
            {
                keys.push_back(values[j]);
            }
            ranks[j] = static_cast<Rank>(keys.size() - 1);
        }
        std::vector<RectangleLisSweep::Item> items;
        items.reserve(ids.size());
        for (const auto i : ids)
        {
            const auto &q = queries_[i];
            const auto lo = std::lower_bound(keys.begin(), keys.end(), q.minimum);
            const auto hi = std::upper_bound(lo, keys.end(), q.maximum);
            if (lo != hi)
            {
                items.push_back({i, static_cast<Rank>(q.left - begin), static_cast<Rank>(q.right - begin),
                                 static_cast<Rank>(lo - keys.begin()), static_cast<Rank>(hi - keys.begin()), 0});
            }
        }
        RectangleLisSweep(static_cast<Rank>(keys.size())).run(ranks, static_cast<Rank>(mid - begin), items, answers_);
    }

public:
    RectangleLisBatch(std::span<const std::int64_t> values, std::span<const RectangleLISQuery> queries, std::span<Id> answers)
        : values_(values), queries_(queries), answers_(answers)
    {
    }

    void solve(std::span<Id> ids) const
    {
        const auto split = std::partition(ids.begin(), ids.end(), [&](Id i)
                                          { return queries_[i].right - queries_[i].left <= 128; });
        direct({ids.begin(), split});
        ids = {split, ids.end()};
        if (ids.size() <= 64)
        {
            direct(ids);
            return;
        }
        auto budget = 3 * values_.size(); // 合計が列 3 本分に満たないときは直接走査する。
        for (const auto i : ids)
        {
            const auto length = queries_[i].right - queries_[i].left;
            if (length >= budget)
            {
                budget = 0;
                break;
            }
            budget -= length;
        }
        if (budget != 0)
        {
            direct(ids);
            return;
        }
        if (monotone(ids))
        {
            return;
        }
        if (few_groups(ids, [](const auto &a, const auto &b)
                       { return a.left == b.left && a.minimum == b.minimum; }, &RectangleLisBatch::from_left))
        {
            return;
        }
        if (few_groups(ids, [](const auto &a, const auto &b)
                       { return a.minimum == b.minimum && a.maximum == b.maximum; }, &RectangleLisBatch::fixed_band))
        {
            return;
        }
        const auto left = queries_[ids.front()].left;
        const auto right = queries_[ids.front()].right;
        if (std::all_of(ids.begin(), ids.end(), [&](Id i)
                        { return queries_[i].left == left; }))
        {
            crossing(left, ids);
        }
        else if (std::all_of(ids.begin(), ids.end(), [&](Id i)
                             { return queries_[i].right == right; }))
        {
            crossing(right, ids);
        }
        else
        {
            divide(0, values_.size(), ids);
        }
    }

private:
    void divide(Id begin, Id end, std::span<Id> ids) const
    {
        if (ids.size() <= 64)
        {
            direct(ids);
            return;
        }
        const auto mid = begin + (end - begin) / 2;
        const auto left = std::partition(ids.begin(), ids.end(), [&](Id i)
                                         { return queries_[i].right <= mid; });
        const auto right = std::partition(left, ids.end(), [&](Id i)
                                          { return queries_[i].left < mid; });
        crossing(mid, {left, right});
        divide(begin, mid, {ids.begin(), left});
        divide(mid, end, {right, ids.end()});
    }
};
} // namespace detail

inline std::vector<std::size_t> rectangle_lis_lengths(std::span<const std::int64_t> values, std::span<const RectangleLISQuery> queries)
{
    detail::check_rectangle_lis_size(values.size(), std::size_t{1} << 30); // 2 * bit_ceil(n) が 32 ビットに収まる。
    std::vector<std::size_t> answers(queries.size()), ids;
    ids.reserve(queries.size());
    for (std::size_t i = 0; i < queries.size(); ++i)
    {
        const auto &q = queries[i];
#ifndef SKIP_RUNTIME_CHECKS
        if (q.left > q.right || q.right > values.size())
        {
            throw std::out_of_range("rectangle_lis_lengths: invalid index interval");
        }
#endif
        if (q.left < q.right && q.minimum <= q.maximum)
        {
            ids.push_back(i);
        }
    }
    detail::RectangleLisBatch(values, queries, answers).solve(ids);
    return answers;
}
#endif
