#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#ifndef SIRKIT_MO_ORDERING_HELPERS_DEFINED
#define SIRKIT_MO_ORDERING_HELPERS_DEFINED
namespace reinsirk::detail {
struct MoOrderEntry { std::size_t id; std::int32_t left, right; };
struct TimedMoOrderEntry { std::size_t id, time; std::int32_t left, right; };

// 幅 d と s = 31 + ceil(log2 d) に対し、2^s / d を切り上げて乗数を作る。
// 0 <= x < 2^31 では x/d からの増分は 1/d 未満で、次の整数には届かない。
// 乗数は 2^32 以下なので、シフト前の積も 2^63 未満に収まる。
class MoBlock
{
    unsigned shift_;
    std::uint64_t scale_;

public:
    explicit MoBlock(std::uint32_t d) noexcept
        : shift_(31u + static_cast<unsigned>(std::bit_width(d - 1))),
          scale_(((std::uint64_t{1} << shift_) + d - 1) / d)
    {
    }
    std::uint64_t operator()(std::int32_t x) const noexcept
    {
        return (static_cast<std::uint64_t>(x) * scale_) >> shift_;
    }
};

inline std::uint64_t mo_integer_sqrt(std::uint64_t value) noexcept
{
    // 平方根の桁数は元の桁数の半分（切り上げ）以下。上限の二乗も 64 ビットに収まる。
    std::uint64_t low = 0, high = (std::uint64_t{1} << ((std::bit_width(value) + 1) / 2)) - 1;
    while (low < high)
    {
        const auto distance = high - low, middle = low + distance / 2 + distance % 2;
        if (middle * middle <= value)
        {
            low = middle;
        }
        else
        {
            high = middle - 1;
        }
    }
    return low;
}
inline void mo_check_width(std::int32_t requested) {
#ifndef SKIP_RUNTIME_CHECKS
    if (requested < 0) throw std::invalid_argument("Mo block size");
#else
    (void)requested;
#endif
}
// 左端の往復QB/3と右端の掃引N^2/(2B)の見積りを基に、実測で係数2を選んだ。
inline std::int32_t mo_static_width(std::int32_t n, std::size_t queries, std::int32_t requested) {
    mo_check_width(requested);
    if (requested > 0) return requested;
    if (n <= 0) return 1;
    // int32_tの正の長さの二乗の2倍はuint64_tに収まる。
    const auto square = static_cast<std::uint64_t>(n) * static_cast<std::uint64_t>(n);
    const auto width = mo_integer_sqrt(2 * square / std::max<std::uint64_t>(1, queries));
    return static_cast<std::int32_t>(std::clamp<std::uint64_t>(width, 1, static_cast<std::uint64_t>(n)));
}
// 伸縮(2/3)QB+N^2/(2B)と時刻UK^2/2の見積りで、時刻1回を伸縮2回分として和を最小にする。
// 導関数が0以上になる最小のBを二分探索する。比較の丸め誤差は幅の選択だけに影響する。
inline std::int32_t mo_timed_width(std::int32_t n, std::size_t queries, std::size_t updates, std::int32_t requested) {
    mo_check_width(requested);
    if (requested > 0) return requested;
    if (n <= 0) return 1;
    const double count = static_cast<double>(std::max<std::size_t>(1, queries)), square = static_cast<double>(n) * static_cast<double>(n);
    const double time_cost = 12.0 * static_cast<double>(updates) * square;
    std::int32_t low = 1, high = n;
    while (low < high) {
        const auto middle = low + (high - low) / 2;
        const auto width = static_cast<double>(middle);
        if (4.0 * count * width * width * width >= 3.0 * square * width + time_cost) high = middle; else low = middle + 1;
    }
    return low;
}
inline void mo_check_range(std::int32_t n, std::int32_t left, std::int32_t right) {
#ifndef SKIP_RUNTIME_CHECKS
    if (left < 0 || left > right || right > n) throw std::out_of_range("Mo range");
#else
    (void)n; (void)left; (void)right;
#endif
}

// 単調な区間が二つまでなら、降順の部分を反転して併合できる。
// ID で照会を区別するので、降順の区間に同値の鍵はない。
template <class Key, class Compare = std::less<>>
inline bool mo_sort_runs(std::vector<Key> &keys, Compare less = {})
{
    const auto last = keys.end();
    const auto run = [&](auto first)
    {
        const auto stop = std::is_sorted_until(first, last, less);
        if (stop != last && stop == first + 1)
        {
            const auto greater = [&](Key a, Key b)
            {
                return less(b, a);
            };
            return std::pair{std::is_sorted_until(stop, last, greater), true};
        }
        return std::pair{stop, false};
    };
    const auto [mid, reverse_first] = run(keys.begin());
    const auto [end, reverse_second] = run(mid);
    if (end != last)
    {
        // 整列にかかる比較回数の目安 t × bit_width(t) が全体の件数以下なら末尾だけ整列する。
        const auto tail = static_cast<std::size_t>(last - mid);
        if (tail > keys.size() / static_cast<std::size_t>(std::bit_width(tail)))
        {
            return false;
        }
        std::sort(mid, last, less);
    }
    else if (reverse_second)
    {
        std::reverse(mid, last);
    }
    if (reverse_first)
    {
        std::reverse(keys.begin(), mid);
    }
    if (mid != last)
    {
        std::inplace_merge(keys.begin(), mid, last, less);
    }
    return true;
}

// 照会は最初から ID 順なので、安定な整列では ID の桁を処理しなくてよい。
// skip は ID と、各ブロック内で一定のため比較を省ける下位桁の合計ビット数。
inline void mo_sort_keys(std::vector<std::uint64_t> &keys, unsigned skip)
{
    if (mo_sort_runs(keys))
    {
        return;
    }
    if (keys.size() < 128)
    {
        std::sort(keys.begin(), keys.end());
        return;
    }
    // 共通の上位桁を除く。未整列のときは、下位 skip ビットを除いても異なる桁が残る。
    std::uint64_t varying = 0;
    for (const auto key : keys)
    {
        varying |= key ^ keys.front();
    }
    const auto high = static_cast<unsigned>(std::bit_width(varying));
    // 1 桁の書き込み先を 512 個以内、照会が少なければ照会数の 2 倍以内に抑える。
    const auto widest = std::min(static_cast<unsigned>(std::bit_width(keys.size())), 9u);
    const unsigned span = high - skip;
    const unsigned passes = (span + widest - 1) / widest;
    const unsigned digit = (span + passes - 1) / passes;
    const std::size_t buckets = std::size_t{1} << digit;
    const auto mask = buckets - 1;
    const auto bucket = [mask](std::uint64_t key, unsigned shift)
    {
        return static_cast<std::size_t>(key >> shift) & mask;
    };
    std::vector<std::uint64_t> buffer(keys.size());
    // 2～4 桁なら一度の走査で全桁の度数を集める。5 桁以上では 1 桁分の表を使い回す。
    const bool together = 2 <= passes && passes <= 4;
    std::vector<std::size_t> freqs(together ? buckets * passes : buckets);
    if (together)
    {
        for (const auto key : keys)
        {
            ++freqs[bucket(key, skip)];
            ++freqs[buckets + bucket(key, skip + digit)];
            if (passes >= 3)
            {
                ++freqs[2 * buckets + bucket(key, skip + 2 * digit)];
            }
            if (passes == 4)
            {
                ++freqs[3 * buckets + bucket(key, skip + 3 * digit)];
            }
        }
    }
    for (unsigned pass = 0; pass < passes; ++pass)
    {
        const unsigned shift = skip + pass * digit;
        std::span start(freqs.data() + (together ? buckets * pass : 0), buckets);
        if (!together)
        {
            if (pass != 0)
            {
                std::fill(start.begin(), start.end(), std::size_t{0});
            }
            for (const auto key : keys)
            {
                ++start[bucket(key, shift)];
            }
        }
        if (start[bucket(keys.front(), shift)] == keys.size())
        {
            continue;
        }
        std::size_t sum = 0;
        for (auto &count : start)
        {
            const auto value = count;
            count = sum;
            sum += value;
        }
        for (const auto key : keys)
        {
            buffer[start[bucket(key, shift)]++] = key;
        }
        keys.swap(buffer);
    }
}

// 鍵と ID が同じ型なら、整列した配列の下位ビットだけを残して返す。
template <class Key>
inline std::vector<std::size_t> mo_ids(std::vector<Key> keys, unsigned id_bits, unsigned skip)
{
    mo_sort_keys(keys, skip);
    const auto id_mask = (Key{1} << id_bits) - 1;
    if constexpr (std::is_same_v<Key, std::size_t>)
    {
        for (auto &key : keys)
        {
            key &= id_mask;
        }
        return keys;
    }
    else
    {
        std::vector<std::size_t> ids;
        ids.reserve(keys.size());
        for (auto key : keys)
        {
            ids.push_back(static_cast<std::size_t>(key & id_mask));
        }
        return ids;
    }
}

// 比較に必要な情報と ID が 64 ビットに収まらない場合も、ID の配列だけを並べ替える。
template <class Compare>
inline std::vector<std::size_t> mo_compare_ids(std::size_t count, Compare less)
{
    std::vector<std::size_t> ids(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        ids[i] = i;
    }
    if (!mo_sort_runs(ids, less))
    {
        std::sort(ids.begin(), ids.end(), less);
    }
    return ids;
}
}
#endif

#ifndef SIRKIT_MO_DEFINED
#define SIRKIT_MO_DEFINED
class Mo {
public:
    struct Query { std::int32_t left, right; bool operator==(const Query&) const = default; };
    struct Window { std::int32_t left, right; bool operator==(const Window&) const = default; };
private:
    std::int32_t length_ = 0;
    std::vector<Query> queries_;
    // 左端のブロック番号、右端、ID の順。蛇行するときだけ奇数ブロックの右端を降順にする。
    std::vector<std::size_t> sorted_ids(std::int32_t width, bool snake) const
    {
        const auto count = queries_.size();
        if (count == 0)
        {
            return {};
        }
        const reinsirk::detail::MoBlock block_of(static_cast<std::uint32_t>(width));
        const auto block_bits = static_cast<unsigned>(std::bit_width(block_of(length_)));
        const auto right_bits = static_cast<unsigned>(std::bit_width(static_cast<std::uint32_t>(length_)));
        const auto id_bits = static_cast<unsigned>(std::bit_width(count - 1));
        if (block_bits + right_bits + id_bits <= 64)
        {
            const auto right_max = (std::uint64_t{1} << right_bits) - 1;
            std::vector<std::uint64_t> keys(count);
            std::uint32_t changing_right = 0;
            for (std::size_t i = 0; i < count; ++i)
            {
                const auto block = block_of(queries_[i].left);
                const auto right = static_cast<std::uint64_t>(queries_[i].right);
                changing_right |= static_cast<std::uint32_t>(queries_[i].right ^ queries_[0].right);
                keys[i] = (((block << right_bits) | (snake && (block & 1) ? right_max - right : right)) << id_bits) | i;
            }
            // 右端がすべて同じなら、反転した桁もブロック内では一定。
            const auto skip = changing_right ? id_bits : id_bits + right_bits;
            return reinsirk::detail::mo_ids(std::move(keys), id_bits, skip);
        }
        return reinsirk::detail::mo_compare_ids(count, [&](std::size_t a, std::size_t b)
                                                {
                                                    const auto ab = block_of(queries_[a].left), bb = block_of(queries_[b].left);
                                                    if (ab != bb)
                                                    {
                                                        return ab < bb;
                                                    }
                                                    const auto ar = queries_[a].right, br = queries_[b].right;
                                                    if (ar != br)
                                                    {
                                                        return snake && (ab & 1) ? ar > br : ar < br;
                                                    }
                                                    return a < b;
                                                });
    }
    std::vector<reinsirk::detail::MoOrderEntry> ordered_entries(std::int32_t width, bool snake) const
    {
        const auto ids = sorted_ids(width, snake);
        std::vector<reinsirk::detail::MoOrderEntry> result;
        result.reserve(ids.size());
        for (const auto id : ids)
        {
            result.push_back({id, queries_[id].left, queries_[id].right});
        }
        return result;
    }

public:
    explicit Mo(std::int32_t n = 0) : length_(n) {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 0) throw std::invalid_argument("Mo length");
#endif
    }
    Mo(const Mo&) = default;
    Mo& operator=(const Mo& other) { if (this != &other) { Mo copy(other); swap(copy); } return *this; }
    Mo(Mo&& other) noexcept { swap(other); }
    Mo& operator=(Mo&& other) noexcept { if (this != &other) { clear(); swap(other); } return *this; }
    void swap(Mo& other) noexcept { std::swap(length_, other.length_); queries_.swap(other.queries_); }
    friend void swap(Mo& a, Mo& b) noexcept { a.swap(b); }
    std::int32_t length() const noexcept { return length_; }
    std::size_t query_count() const noexcept { return queries_.size(); }
    bool empty() const noexcept { return queries_.empty(); }
    std::span<const Query> queries() const noexcept { return queries_; }
    Query query(std::size_t id) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (id >= queries_.size()) throw std::out_of_range("Mo query ID");
#endif
        return queries_[id];
    }
    std::size_t add_query(std::int32_t left, std::int32_t right) {
        reinsirk::detail::mo_check_range(length_, left, right); const auto id = queries_.size(); queries_.push_back({left, right}); return id;
    }
    std::int32_t block_size(std::int32_t requested = 0) const { return reinsirk::detail::mo_static_width(length_, queries_.size(), requested); }
    std::vector<std::size_t> order(std::int32_t requested = 0) const {
        return sorted_ids(block_size(requested), true);
    }
    template<class AddLeft, class AddRight, class EraseLeft, class EraseRight, class Answer>
    Window run(AddLeft&& add_left, AddRight&& add_right, EraseLeft&& erase_left, EraseRight&& erase_right, Answer&& answer, std::int32_t requested = 0) const {
        const auto entries = ordered_entries(block_size(requested), true); if (entries.empty()) return {0, 0};
        auto left = entries.front().left, right = left;
        // callbackの書き込みと別名にならないよう、要求は値で読む。
        for (const auto entry : entries) {
            // 広げる側を先に動かす。各端点の移動範囲は移動前の両端と次の照会だけで決まる。
            for (auto i = left; i > entry.left;)
            {
                std::invoke(add_left, --i);
            }
            for (auto i = right; i < entry.right; ++i)
            {
                std::invoke(add_right, i);
            }
            for (auto i = left; i < entry.left; ++i)
            {
                std::invoke(erase_left, i);
            }
            for (auto i = right; i > entry.right;)
            {
                std::invoke(erase_right, --i);
            }
            left = entry.left;
            right = entry.right;
            std::invoke(answer, entry.id);
        }
        return {left, right};
    }
    template<class Add, class Erase, class Answer>
    Window run(Add&& add, Erase&& erase, Answer&& answer, std::int32_t requested = 0) const { return run(add, add, erase, erase, answer, requested); }
    template<class AddLeft, class AddRight, class Snapshot, class Rollback, class Reset, class Answer>
    requires std::is_invocable_v<Answer&, std::size_t>
    void run_rollback(AddLeft&& add_left, AddRight&& add_right, Snapshot&& snapshot, Rollback&& rollback, Reset&& reset, Answer&& answer, std::int32_t requested = 0) const {
        const auto width = block_size(requested); const auto entries = ordered_entries(width, false);
        for (std::size_t i = 0; i < entries.size();) {
            // 右端の昇順なので、同じブロック内に収まる照会を空の集計から先に処理できる。
            const auto block = entries[i].left / width;
            // 左端が length_ の空区間もある。ブロックの所属判定には切り詰める前の境界を使う。
            const auto next = (std::int64_t{block} + 1) * width;
            const auto end = static_cast<std::int32_t>(std::min<std::int64_t>(length_, next));
            auto right = end;
            for (; i < entries.size() && entries[i].left < next && entries[i].right <= end; ++i)
            {
                const auto entry = entries[i];
                std::invoke(snapshot);
                for (auto index = entry.left; index < entry.right; ++index)
                {
                    std::invoke(add_right, index);
                }
                std::invoke(answer, entry.id);
                std::invoke(rollback);
            }
            for (; i < entries.size() && entries[i].left < next; ++i)
            {
                const auto entry = entries[i];
                for (auto j = right; j < entry.right; ++j)
                {
                    std::invoke(add_right, j);
                }
                right = entry.right;
                std::invoke(snapshot);
                for (auto index = end; index > entry.left;)
                {
                    std::invoke(add_left, --index);
                }
                std::invoke(answer, entry.id);
                std::invoke(rollback);
            }
            if (right > end) std::invoke(reset);
        }
    }
    template<class Add, class Snapshot, class Rollback, class Reset, class Answer>
    void run_rollback(Add&& add, Snapshot&& snapshot, Rollback&& rollback, Reset&& reset, Answer&& answer, std::int32_t requested = 0) const {
        run_rollback(add, add, snapshot, rollback, reset, answer, requested);
    }
    void reserve_queries(std::size_t capacity) { queries_.reserve(capacity); }
    void clear_requests() noexcept { queries_.clear(); }
    void reset(std::int32_t n = 0) { Mo next(n); swap(next); }
    void clear() noexcept { queries_.clear(); length_ = 0; }
};
#endif

#ifndef SIRKIT_MO_WITH_UPDATES_DEFINED
#define SIRKIT_MO_WITH_UPDATES_DEFINED
class MoWithUpdates {
public:
    struct Query { std::int32_t left, right; std::size_t time; bool operator==(const Query&) const = default; };
    struct State { std::int32_t left, right; std::size_t time; bool operator==(const State&) const = default; };
private:
    std::int32_t length_ = 0;
    std::vector<Query> queries_;
    std::vector<std::int32_t> updates_;
    // 左端のブロック番号が奇数なら右端のブロックを逆順にする。
    // 左右の番号の和が奇数なら時刻を逆順にする。同じ時刻なら ID 順。
    std::vector<std::size_t> sorted_ids(std::int32_t width) const
    {
        const auto count = queries_.size();
        if (count == 0)
        {
            return {};
        }
        const reinsirk::detail::MoBlock block_of(static_cast<std::uint32_t>(width));
        const auto block_bits = static_cast<unsigned>(std::bit_width(block_of(length_)));
        const auto time_bits = static_cast<unsigned>(std::bit_width(updates_.size()));
        const auto id_bits = static_cast<unsigned>(std::bit_width(count - 1));
        if (2 * block_bits + time_bits + id_bits <= 64)
        {
            const auto block_max = (std::uint64_t{1} << block_bits) - 1, time_max = (std::uint64_t{1} << time_bits) - 1;
            std::vector<std::uint64_t> keys(count);
            std::size_t changing_time = 0;
            for (std::size_t i = 0; i < count; ++i)
            {
                const auto &q = queries_[i];
                const auto left_block = block_of(q.left);
                const auto right_block = block_of(q.right);
                const auto time = static_cast<std::uint64_t>(q.time);
                changing_time |= q.time ^ queries_[0].time;
                const auto right_key = (left_block & 1) ? block_max - right_block : right_block;
                const auto time_key = ((left_block ^ right_block) & 1) ? time_max - time : time;
                keys[i] = (((((left_block << block_bits) | right_key) << time_bits) | time_key) << id_bits) | i;
            }
            // 同じ時刻への照会だけなら、左右のブロックで順序が決まる。
            const auto skip = changing_time ? id_bits : id_bits + time_bits;
            return reinsirk::detail::mo_ids(std::move(keys), id_bits, skip);
        }
        return reinsirk::detail::mo_compare_ids(count, [&](std::size_t a, std::size_t b)
                                                {
                                                    const auto &x = queries_[a];
                                                    const auto &y = queries_[b];
                                                    const auto xl = block_of(x.left), yl = block_of(y.left);
                                                    if (xl != yl)
                                                    {
                                                        return xl < yl;
                                                    }
                                                    const auto xr = block_of(x.right), yr = block_of(y.right);
                                                    if (xr != yr)
                                                    {
                                                        return (xl & 1) ? xr > yr : xr < yr;
                                                    }
                                                    if (x.time != y.time)
                                                    {
                                                        return ((xl ^ xr) & 1) ? x.time > y.time : x.time < y.time;
                                                    }
                                                    return a < b;
                                                });
    }
    std::vector<reinsirk::detail::TimedMoOrderEntry> ordered_entries(std::int32_t width) const
    {
        const auto ids = sorted_ids(width);
        std::vector<reinsirk::detail::TimedMoOrderEntry> result;
        result.reserve(ids.size());
        for (const auto id : ids)
        {
            const auto &q = queries_[id];
            result.push_back({id, q.time, q.left, q.right});
        }
        return result;
    }

public:
    explicit MoWithUpdates(std::int32_t n = 0) : length_(n) {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 0) throw std::invalid_argument("Mo length");
#endif
    }
    MoWithUpdates(const MoWithUpdates&) = default;
    MoWithUpdates& operator=(const MoWithUpdates& other) { if (this != &other) { MoWithUpdates copy(other); swap(copy); } return *this; }
    MoWithUpdates(MoWithUpdates&& other) noexcept { swap(other); }
    MoWithUpdates& operator=(MoWithUpdates&& other) noexcept { if (this != &other) { clear(); swap(other); } return *this; }
    void swap(MoWithUpdates& other) noexcept { std::swap(length_, other.length_); queries_.swap(other.queries_); updates_.swap(other.updates_); }
    friend void swap(MoWithUpdates& a, MoWithUpdates& b) noexcept { a.swap(b); }
    std::int32_t length() const noexcept { return length_; }
    std::size_t query_count() const noexcept { return queries_.size(); }
    std::size_t update_count() const noexcept { return updates_.size(); }
    bool empty() const noexcept { return queries_.empty(); }
    std::span<const Query> queries() const noexcept { return queries_; }
    std::span<const std::int32_t> updates() const noexcept { return updates_; }
    Query query(std::size_t id) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (id >= queries_.size()) throw std::out_of_range("Mo query ID");
#endif
        return queries_[id];
    }
    std::int32_t update_position(std::size_t id) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (id >= updates_.size()) throw std::out_of_range("Mo update ID");
#endif
        return updates_[id];
    }
    std::size_t add_update(std::int32_t position) {
#ifndef SKIP_RUNTIME_CHECKS
        if (position < 0 || position >= length_) throw std::out_of_range("Mo update position");
#endif
        const auto id = updates_.size(); updates_.push_back(position); return id;
    }
    std::size_t add_query(std::int32_t left, std::int32_t right) { return add_query(left, right, updates_.size()); }
    std::size_t add_query(std::int32_t left, std::int32_t right, std::size_t time) {
        reinsirk::detail::mo_check_range(length_, left, right);
#ifndef SKIP_RUNTIME_CHECKS
        if (time > updates_.size()) throw std::out_of_range("Mo query time");
#endif
        const auto id = queries_.size(); queries_.push_back({left, right, time}); return id;
    }
    std::int32_t block_size(std::int32_t requested = 0) const { return reinsirk::detail::mo_timed_width(length_, queries_.size(), updates_.size(), requested); }
    std::vector<std::size_t> order(std::int32_t requested = 0) const {
        return sorted_ids(block_size(requested));
    }
    template<class AddLeft, class AddRight, class EraseLeft, class EraseRight, class Apply, class Undo, class Answer>
    State run(AddLeft&& add_left, AddRight&& add_right, EraseLeft&& erase_left, EraseRight&& erase_right,
              Apply&& apply, Undo&& undo, Answer&& answer, std::int32_t requested = 0) const {
        const auto entries = ordered_entries(block_size(requested)); if (entries.empty()) return {0, 0, 0};
        auto left = entries.front().left, right = left; std::size_t time = 0;
        // callbackの書き込みと別名にならないよう、要求は値で読む。
        for (const auto entry : entries) {
            if (time < entry.time)
            {
                do
                {
                    std::invoke(apply, time, left, right);
                    ++time;
                } while (time < entry.time);
            }
            else
            {
                while (time > entry.time)
                {
                    std::invoke(undo, --time, left, right);
                }
            }
            for (auto i = left; i > entry.left;)
            {
                std::invoke(add_left, --i);
            }
            for (auto i = right; i < entry.right; ++i)
            {
                std::invoke(add_right, i);
            }
            for (auto i = left; i < entry.left; ++i)
            {
                std::invoke(erase_left, i);
            }
            for (auto i = right; i > entry.right;)
            {
                std::invoke(erase_right, --i);
            }
            left = entry.left;
            right = entry.right;
            std::invoke(answer, entry.id);
        }
        return {left, right, time};
    }
    template<class Add, class Erase, class Apply, class Undo, class Answer>
    State run(Add&& add, Erase&& erase, Apply&& apply, Undo&& undo, Answer&& answer, std::int32_t requested = 0) const { return run(add, add, erase, erase, apply, undo, answer, requested); }
    void reserve_queries(std::size_t capacity) { queries_.reserve(capacity); }
    void reserve_updates(std::size_t capacity) { updates_.reserve(capacity); }
    void clear_requests() noexcept { queries_.clear(); updates_.clear(); }
    void reset(std::int32_t n = 0) { MoWithUpdates next(n); swap(next); }
    void clear() noexcept { clear_requests(); length_ = 0; }
};
#endif
