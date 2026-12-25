#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 093c8ecbd31586e38b5e54534ed0910f412bda57d10f32f0d7981fe7b982203f
// Verify: https://judge.yosupo.jp/problem/static_range_sum_with_upper_bound
// Submission: https://judge.yosupo.jp/submission/426911

// Library: DataStructure/Offline_Range_Count_Sum.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（多分木の累積和）: https://en.algorithmica.org/hpc/data-structures/segment-trees/
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/offline_range_count_sum.md
//
// API一覧
// RangeUpperBoundQuery<T>{left,right,upper}: 0始まり半開区間[left,right)と上限。Tはint32_tかuint32_t。
// offline_range_count_sum_leq(values,queries): 各区間で値がupper以下の要素の個数と和を入力順に返す。
//   valuesは同じTの連続列、queriesは長さとランダムアクセスを持つ照会列。どちらも変更しない。
// RangeCountSum{count,sum}: 個数はuint32_t、合計はint64_t。重複も数え、空区間では両方0。
// n,qは各INT32_MAX以下。時間O((n+q+1)log(n+2))、追加領域O(n+q+1)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <ranges>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_OFFLINE_RANGE_COUNT_SUM_DEFINED
#define SIRKIT_OFFLINE_RANGE_COUNT_SUM_DEFINED

template <class T = std::int32_t>
    requires(std::same_as<T, std::int32_t> || std::same_as<T, std::uint32_t>)
struct RangeUpperBoundQuery
{
    using value_type = T;
    std::size_t left, right;
    T upper;
};

struct RangeCountSum
{
    std::uint32_t count;
    std::int64_t sum;

    bool operator==(const RangeCountSum &) const = default;
};

namespace detail
{
class OfflineRangeCountSum
{
    using Index = std::uint32_t;
    using Word = std::uint64_t;
    static constexpr Index kQuery = Index{1} << 31;
    struct Event
    {
        Index key, id;
    };

    // 位置の下位16ビットを4桁に分け、各桁の子の境界に排他的前方和を持つ。
    // 部分ブロックには最大65535個しかないため、和48ビットと個数16ビットを足し合わせられる。
    class Prefixes
    {
        struct alignas(64) Block
        {
            Word sums[16];
        };
        static constexpr auto kMasks = []
        {
            std::array<Block, 16> masks{};
            for (Index i = 0; i < 16; ++i)
            {
                for (Index j = i + 1; j < 16; ++j)
                {
                    masks[i].sums[j] = ~Word{};
                }
            }
            return masks;
        }();

        std::array<std::vector<Block>, 4> levels_;
        // 完全な65536要素ブロックは個数と和を別々に持つ。
        alignas(64) std::array<Word, 8> sums_{};
        alignas(64) std::array<Index, 8> counts_{};
        std::vector<RangeCountSum> fenwick_;

        static Word partial(const std::vector<Block> &level, Index end)
        {
            return level[end >> 4].sums[end & 15];
        }
        static void add_partial(std::vector<Block> &level, Index pos, Word value)
        {
            auto &block = level[pos >> 4];
            const auto &mask = kMasks[pos & 15];
            for (Index j = 0; j < 16; ++j)
            {
                block.sums[j] += mask.sums[j] & value;
            }
        }

        RangeCountSum prefix(Index end) const
        {
            const Word part = partial(levels_[0], end) + partial(levels_[1], end >> 4) +
                              partial(levels_[2], end >> 8) + partial(levels_[3], end >> 12);
            end >>= 16;
            RangeCountSum result{static_cast<Index>(part & 65535), static_cast<std::int64_t>(part >> 16)};
            if (fenwick_.empty())
            {
                result.count += counts_[end];
                result.sum += static_cast<std::int64_t>(sums_[end]);
                return result;
            }
            for (; end; end &= end - 1)
            {
                result.count += fenwick_[end].count;
                result.sum += fenwick_[end].sum;
            }
            return result;
        }

    public:
        explicit Prefixes(Index n)
        {
            for (auto &level : levels_)
            {
                n >>= 4;
                level.resize(n + 1);
            }
            if (n >= counts_.size())
            {
                fenwick_.resize(n + 1);
            }
        }

        auto leaf_bytes() const
        {
            return std::as_bytes(std::span(levels_[0]));
        }

        void add(Index pos, Index key)
        {
            const auto packed = (Word{key} << 16) + 1;
            add_partial(levels_[0], pos, packed);
            add_partial(levels_[1], pos >> 4, packed);
            add_partial(levels_[2], pos >> 8, packed);
            add_partial(levels_[3], pos >> 12, packed);
            pos >>= 16;
            if (fenwick_.empty())
            {
                const auto &mask = kMasks[pos];
                for (Index j = 0; j < 8; ++j)
                {
                    sums_[j] += mask.sums[j] & key;
                    counts_[j] += mask.sums[j] & 1;
                }
                return;
            }
            for (++pos; pos < fenwick_.size(); pos += pos & -pos)
            {
                ++fenwick_[pos].count;
                fenwick_[pos].sum += key;
            }
        }

        RangeCountSum range(Index left, Index right) const
        {
            const auto l = prefix(left), r = prefix(right);
            return {r.count - l.count, r.sum - l.sum};
        }
    };

    template <class T>
    static constexpr Index key(T value) noexcept
    {
        return static_cast<Index>(value) - static_cast<Index>(std::numeric_limits<T>::min());
    }

    static Index offsets(std::span<Index> counts)
    {
        Index start = 0, largest = 0;
        for (auto &count : counts)
        {
            largest = std::max(largest, count);
            start += std::exchange(count, start);
        }
        return largest;
    }

    // 上位11ビットによる区分に、値の集中する範囲の細かい区分を加える。
    // どちらも単調なので順序は変わらず、標本が外れても区分内は下位21ビットで整列できる。
    struct Buckets
    {
        static constexpr Index kBins = 2048 + 513;
        Index shift, base;
        bool refine;

        template <class T, class Iterator>
        Buckets(std::span<const T> a, Iterator queries, Index q, Index minimum, Index maximum)
        {
            std::array<Index, 192> sample;
            for (Index i = 0; i < 96; ++i)
            {
                sample[2 * i] = key(a[a.size() * Word{i} / 96]);
                sample[2 * i + 1] = key(queries[Word{q} * i / 96].upper);
            }
            std::sort(sample.begin(), sample.end());
            const int bits = std::bit_width(sample[8] ^ sample[183]);
            shift = std::clamp(bits - 9, 0, 21);
            base = (sample[8] >> shift) & ~Index{511};
            if (shift == 21)
            {
                base = 0;
            }
            refine = false;
            if (shift < 21)
            {
                Index diff = minimum ^ maximum;
                for (auto v : a)
                {
                    diff |= key(v) ^ minimum;
                }
                refine = (diff >> (shift + 9)) != 0;
            }
        }

        Index operator()(Index x) const
        {
            const auto coarse = x >> 21;
            const auto fine = x >> shift;
            if (!refine)
            {
                return fine - base;
            }
            return coarse + (fine < base ? 0 : 1 + std::min<Index>(fine - base, 512));
        }
    };

    // 同じ値なら元の配列の要素が照会より先になるよう、全段で安定に分配する。
    static const Event *sort_bucket(Event *events, Index len, Event *tmp)
    {
        Index diff = 0;
        for (Index i = 1; i < len; ++i)
        {
            diff |= events[i].key ^ events[0].key;
        }
        if (!diff)
        {
            return events;
        }
        // 小さい区分では同値の順序を保って挿入する。基数ソートが1段で済む
        // 場合は度数表を作る負担が小さくなるので、切り替える件数も下げる。
        const Index limit = diff < 1024 ? 24 : 32;
        if (len <= limit)
        {
            for (Index i = 1; i < len; ++i)
            {
                const auto current = events[i];
                auto j = i;
                while (j && current.key < events[j - 1].key)
                {
                    events[j] = events[j - 1];
                    --j;
                }
                events[j] = current;
            }
            return events;
        }
        std::array<Index, 1024> low{};
        std::array<Index, 2048> high{};
        if (diff < 1024)
        {
            for (Index i = 0; i < len; ++i)
            {
                ++low[events[i].key & 1023];
            }
        }
        else
        {
            for (Index i = 0; i < len; ++i)
            {
                ++low[events[i].key & 1023];
                ++high[(events[i].key >> 10) & 2047];
            }
        }
        offsets(low);
        for (Index i = 0; i < len; ++i)
        {
            tmp[low[events[i].key & 1023]++] = events[i];
        }
        if (diff < 1024)
        {
            return tmp;
        }
        offsets(high);
        for (Index i = 0; i < len; ++i)
        {
            events[high[(tmp[i].key >> 10) & 2047]++] = tmp[i];
        }
        return events;
    }

    // 値が2種類までなら、小さい値の個数だけで和も分かる。
    template <class T, class Iterator>
    static bool binary_values(std::span<const T> a, Iterator queries, std::vector<RangeCountSum> &out)
    {
        const auto first = a.front();
        const auto next = std::find_if(a.begin(), a.end(),
                                       [first](T x)
                                       {
                                           return x != first;
                                       });
        if (next == a.end())
        {
            for (Index i = 0; i < out.size(); ++i)
            {
                const auto [left, right, upper] = queries[i];
                const auto n = first <= upper ? static_cast<Index>(right - left) : 0;
                out[i] = {n, std::int64_t{n} * first};
            }
            return true;
        }
        const auto [low, high] = std::minmax(first, *next);
        if (!std::all_of(next, a.end(),
                         [=](T x)
                         {
                             return (x == low) | (x == high);
                         }))
        {
            return false;
        }
        auto count = std::make_unique_for_overwrite<Index[]>(a.size() + 1);
        count[0] = 0;
        for (Index i = 0; i < a.size(); ++i)
        {
            count[i + 1] = count[i] + (a[i] == low);
        }
        for (Index i = 0; i < out.size(); ++i)
        {
            const auto [left, right, upper] = queries[i];
            const auto small = count[right] - count[left];
            const auto x = low <= upper ? small : 0;
            const auto y = high <= upper ? static_cast<Index>(right - left) - small : 0;
            out[i] = {x + y, std::int64_t{x} * low + std::int64_t{y} * high};
        }
        return true;
    }

    // 配列と上限列がそれぞれ単調なら、どちらも小さい側から1回ずつ走査する。
    template <class T, class Iterator>
    static bool ordered(std::span<const T> a, Iterator queries, std::vector<RangeCountSum> &out)
    {
        const bool reverse = a.front() > a.back();
        if (reverse ? !std::is_sorted(a.rbegin(), a.rend()) : !std::is_sorted(a.begin(), a.end()))
        {
            return false;
        }
        const auto m = out.size();
        const bool backward = queries[0].upper > queries[m - 1].upper;
        const auto index = [=](std::size_t j)
        {
            return backward ? m - 1 - j : j;
        };
        for (std::size_t i = 1; i < m; ++i)
        {
            if (queries[index(i)].upper < queries[index(i - 1)].upper)
            {
                return false;
            }
        }
        auto prefix = std::make_unique_for_overwrite<std::int64_t[]>(a.size() + 1);
        prefix[0] = 0;
        std::size_t end = 0;
        for (std::size_t i = 0; i < m; ++i)
        {
            const auto id = index(i);
            auto [left, right, upper] = queries[id];
            while (end < a.size())
            {
                const auto value = a[reverse ? a.size() - 1 - end : end];
                if (value > upper)
                {
                    break;
                }
                prefix[end + 1] = prefix[end] + value;
                ++end;
            }
            if (reverse)
            {
                const auto l = a.size() - right;
                right = a.size() - left;
                left = l;
            }
            left = std::min(left, end);
            right = std::min(right, end);
            out[id] = {static_cast<Index>(right - left), prefix[right] - prefix[left]};
        }
        return true;
    }

    static constexpr Index kBoundCount = 16;

    // 上限が少数の連続した値なら各上限ごとに単純な前方和を作る。
    template <class T, class Iterator>
    static void few_bounds(std::span<const T> a, Iterator queries, std::vector<RangeCountSum> &out,
                           Index minimum)
    {
        std::array<Index, kBoundCount> counts{};
        for (Index i = 0; i < out.size(); ++i)
        {
            ++counts[key(queries[i].upper) - minimum];
        }
        offsets(counts);
        auto order = std::make_unique_for_overwrite<Index[]>(out.size());
        for (Index i = 0; i < out.size(); ++i)
        {
            order[counts[key(queries[i].upper) - minimum]++] = i;
        }
        auto prefix = std::make_unique_for_overwrite<RangeCountSum[]>(a.size() + 1);
        prefix[0] = {};
        Index start = 0;
        for (Index bin = 0; bin < counts.size(); ++bin)
        {
            if (start == counts[bin])
            {
                continue;
            }
            RangeCountSum sum{};
            for (Index j = 0; j < a.size(); ++j)
            {
                const bool take = key(a[j]) <= minimum + bin;
                sum.count += take;
                sum.sum += take ? a[j] : T{};
                prefix[j + 1] = sum;
            }
            for (; start < counts[bin]; ++start)
            {
                auto &item = out[order[start]];
                const auto l = prefix[item.count], r = prefix[item.sum];
                item = {r.count - l.count, r.sum - l.sum};
            }
        }
    }

    template <class T>
    static void sweep(const Event *events, Index len, Prefixes &tree, std::vector<RangeCountSum> &out)
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__))
        // 要素の位置または照会番号から、少し後に参照するデータを先読みする。
        // 葉は1要素あたりWordを1個、出力は照会あたりRangeCountSumを1個持つ。
        const std::byte *base[2] = {tree.leaf_bytes().data(), std::as_bytes(std::span(out)).data()};
#endif
        for (Index i = 0; i < len; ++i)
        {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__))
            if (len - i > 24)
            {
                const auto id = events[i + 24].id;
                const auto flag = id >> 31;
                constexpr std::size_t strides[] = {sizeof(Word), sizeof(RangeCountSum)};
                const auto offset = (id & (kQuery - 1)) * strides[flag];
                __builtin_prefetch(base[flag] + offset, 1);
            }
#endif
            const auto [x, id] = events[i];
            if (id < kQuery)
            {
                tree.add(id, x);
            }
            else
            {
                auto &item = out[id - kQuery];
                item = tree.range(item.count, static_cast<Index>(item.sum));
                item.sum += std::int64_t{item.count} * std::numeric_limits<T>::min();
            }
        }
    }

public:
    static Index checked_size(std::size_t size)
    {
        if (size >= kQuery)
        {
            throw std::length_error("offline_range_count_sum_leq: size");
        }
        return static_cast<Index>(size);
    }

    template <class T, class Iterator>
    static std::vector<RangeCountSum> solve(std::span<const T> a, Iterator queries, Index q)
    {
        const Index n = checked_size(a.size());
        std::vector<RangeCountSum> out;
        out.reserve(q);
        if (!q)
        {
            return out;
        }
        // 出力先は回答が決まるまで元の区間の両端を保持する。
        Word work = 0;
        Index minimum = ~Index{}, maximum = 0;
        for (Index i = 0; i < q; ++i)
        {
            const auto [left, right, upper] = queries[i];
#ifndef SKIP_RUNTIME_CHECKS
            if (left > right || right > n)
            {
                throw std::out_of_range("offline_range_count_sum_leq: invalid range");
            }
#endif
            work += right - left;
            minimum = std::min(minimum, key(upper));
            maximum = std::max(maximum, key(upper));
            out.push_back({static_cast<Index>(left), static_cast<std::int64_t>(right)});
        }

        if (work <= 12 * Word{n + q})
        {
            for (Index i = 0; i < q; ++i)
            {
                const auto [left, right, upper] = queries[i];
                RangeCountSum sum{};
                for (auto j = left; j < right; ++j)
                {
                    const bool take = a[j] <= upper;
                    sum.count += take;
                    sum.sum += take ? a[j] : T{};
                }
                out[i] = sum;
            }
            return out;
        }
        if (binary_values(a, queries, out) || ordered(a, queries, out)) [[unlikely]]
        {
            return out;
        }
        if (maximum - minimum < kBoundCount)
        {
            few_bounds(a, queries, out, minimum);
            return out;
        }

        const Buckets bucket(a, queries, q, minimum, maximum);
        std::array<Index, Buckets::kBins> counts{};
        for (const auto x : a)
        {
            ++counts[bucket(key(x))];
        }
        for (Index i = 0; i < q; ++i)
        {
            ++counts[bucket(key(queries[i].upper))];
        }
        const Index largest = offsets(counts);
        auto events = std::make_unique_for_overwrite<Event[]>(n + q);
        auto tmp = std::make_unique_for_overwrite<Event[]>(largest);
        for (Index i = 0; i < n; ++i)
        {
            const auto x = key(a[i]);
            events[counts[bucket(x)]++] = {x, i};
        }
        for (Index i = 0; i < q; ++i)
        {
            const auto x = key(queries[i].upper);
            events[counts[bucket(x)]++] = {x, i + kQuery};
        }
        Prefixes tree(n);
        Index start = 0;
        // 最大の上限が属する区分まで処理すれば、全照会への回答がそろう。
        for (const auto stop : std::span(counts).first(bucket(maximum) + 1))
        {
            if (start != stop)
            {
                const auto sorted = sort_bucket(events.get() + start, stop - start, tmp.get());
                sweep<T>(sorted, stop - start, tree, out);
                start = stop;
            }
        }
        return out;
    }
};
} // namespace detail

template <class Queries>
    requires std::ranges::sized_range<const Queries> && std::ranges::random_access_range<const Queries>
[[nodiscard]] std::vector<RangeCountSum> offline_range_count_sum_leq(
    std::span<const typename std::ranges::range_value_t<const Queries>::value_type> values,
    const Queries &queries)
{
    using Query = std::ranges::range_value_t<const Queries>;
    static_assert(std::same_as<Query, RangeUpperBoundQuery<typename Query::value_type>>);
    using Solver = detail::OfflineRangeCountSum;
    return Solver::solve(values, std::ranges::begin(queries),
                         Solver::checked_size(std::ranges::size(queries)));
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify support: Verify/current/common/unsigned_batch_io.hpp
// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_BATCH_IO_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_BATCH_IO_DEFINED
// Verify support: Verify/current/common/unsigned_block_input.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

#ifndef SIRKIT_VERIFY_UNSIGNED_BLOCK_INPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_BLOCK_INPUT_DEFINED

// Reads whitespace-delimited unsigned 32-bit decimal fields, up to ten digits each.
class VerifyUnsignedBlockInput
{
    static constexpr std::size_t block = 128 * 1024;
    static constexpr std::size_t lookahead = 10;
    std::FILE *file_;
    std::array<unsigned char, block + lookahead> buffer_;
    std::size_t position_ = 0;
    std::size_t end_ = 0;
    bool eof_ = false;

    void refill()
    {
        const auto remaining = end_ - position_;
        std::memmove(buffer_.data(), buffer_.data() + position_, remaining);
        const auto read = std::fread(buffer_.data() + remaining, 1, block - remaining, file_);
        position_ = 0;
        end_ = remaining + read;
        eof_ = read < block - remaining;
        std::fill_n(buffer_.data() + end_, lookahead, 0);
    }

    static std::uint32_t parse(const unsigned char *&cursor)
    {
        std::uint32_t value = 0;
        if constexpr (std::endian::native == std::endian::little)
        {
            std::uint64_t word;
            std::memcpy(&word, cursor, sizeof(word));
            constexpr std::uint64_t zero = 0x3030303030303030ULL;
            constexpr std::uint64_t bias = 0x4646464646464646ULL;
            constexpr std::uint64_t high = 0x8080808080808080ULL;
            // 連続する8桁を、2桁・4桁のまとまりに順に変換する。
            if ((((word - zero) | (word + bias)) & high) == 0)
            {
                const auto digits = word & 0x0f0f0f0f0f0f0f0fULL;
                const auto pairs = (digits * 10 + (digits >> 8)) & 0x00ff00ff00ff00ffULL;
                const auto quads = (pairs * 100 + (pairs >> 16)) & 0x0000ffff0000ffffULL;
                value = static_cast<std::uint32_t>(quads) * 10000 + static_cast<std::uint32_t>(quads >> 32);
                cursor += 8;
            }
        }
        while (static_cast<unsigned>(*cursor - '0') < 10)
        {
            value = value * 10 + (*cursor - '0');
            ++cursor;
        }
        return value;
    }

public:
    explicit VerifyUnsignedBlockInput(std::FILE *file = stdin) : file_(file) {}

    bool read(std::span<std::uint32_t> values)
    {
        auto *out = values.data();
        std::size_t written = 0;
        while (written < values.size())
        {
            if (!eof_ && end_ - position_ < lookahead)
            {
                refill();
            }
            const auto *cursor = buffer_.data() + position_;
            const auto *end = buffer_.data() + (eof_ ? end_ : end_ - lookahead + 1);
            while (cursor < end && written < values.size())
            {
                if (*cursor <= ' ')
                {
                    ++cursor;
                    continue;
                }
                const auto *start = cursor;
                out[written] = parse(cursor);
                if (cursor == start)
                {
                    return false;
                }
                ++written;
                if (cursor < buffer_.data() + end_)
                {
                    ++cursor;
                }
            }
            position_ = static_cast<std::size_t>(cursor - buffer_.data());
            if (eof_ && position_ == end_)
            {
                break;
            }
        }
        return written == values.size();
    }
};
#endif


#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <type_traits>

#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
#include <immintrin.h>
#endif

namespace verify_unsigned_batch
{
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
inline std::uint32_t separators(const unsigned char *data)
{
    const auto bytes = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(data));
    const auto spaces = _mm256_cmpgt_epi8(_mm256_set1_epi8('!'), bytes);
    return static_cast<std::uint32_t>(_mm256_movemask_epi8(spaces));
}

// 区切りの直前の16バイトから末尾のlen桁だけを残す。1フィールドは最大10桁。
inline std::uint32_t decimal(const unsigned char *end, unsigned len)
{
    static constexpr auto masks = []
    {
        std::array<unsigned char, 32> arr{};
        for (unsigned j = 16; j < 32; ++j)
        {
            arr[j] = 15;
        }
        return arr;
    }();
    const auto bytes = _mm_loadu_si128(reinterpret_cast<const __m128i *>(end - 16));
    const auto mask = _mm_loadu_si128(reinterpret_cast<const __m128i *>(masks.data() + len));
    const auto digits = _mm_and_si128(bytes, mask);
    // 10a+b、100a+b の順にまとめ、最後は4桁ずつ重みを掛けて足す。
    const auto pairs = _mm_maddubs_epi16(digits, _mm_set1_epi16(0x010a));
    const auto quads = _mm_madd_epi16(pairs, _mm_set1_epi32(0x00010064));
    const auto weighted = _mm_mullo_epi32(quads, _mm_set_epi32(1, 10000, 100000000, 0));
    const auto halves = _mm_add_epi32(weighted, _mm_srli_si128(weighted, 8));
    return static_cast<std::uint32_t>(_mm_cvtsi128_si32(_mm_add_epi32(halves, _mm_srli_si128(halves, 4))));
}
#endif

// 空白区切りの非負32ビット整数、1フィールド1～10桁。指定個数の読み取りを繰り返せる。
class Reader
{
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
    static constexpr std::size_t kBlock = 128 * 1024;
    // 各区切りより前の16バイトを読めるようにし、末尾に64バイトの埋め草を置く。
    alignas(64) unsigned char storage_[kBlock + 128]{};
    std::size_t carry_ = 0;
    bool eof_{};
#else
    VerifyUnsignedBlockInput input_;
#endif
public:
    template <bool Last = false, class T = std::uint32_t>
    bool read(std::span<T> values)
    {
        static_assert(std::is_same_v<T, std::uint32_t> || std::is_same_v<T, std::int64_t>);
        if (values.empty())
        {
            return true;
        }

#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
        auto *data = storage_ + 64;
        auto *out = values.data();
        auto *last = out + values.size();
        while (true)
        {
            const auto capacity = kBlock - carry_;
            const auto read = eof_ ? 0 : std::fread(data + carry_, 1, capacity, stdin);
            eof_ = read < capacity;
            const auto size = carry_ + read;
            const auto limit = (size + (eof_ ? 64 : 0)) & ~std::size_t{63};
            if (eof_)
            {
                std::fill_n(data + size, limit - size, 0);
            }
            unsigned start = 0;
            for (unsigned i = 0; i < limit; i += 64)
            {
                auto mask = separators(data + i) | (std::uint64_t{separators(data + i + 32)} << 32);
                while (mask)
                {
                    const unsigned end = i + std::countr_zero(mask);
                    mask &= mask - 1;
                    const unsigned len = end - start;
                    start = end + 1;
                    if (!len)
                    {
                        continue;
                    }
                    if (len > 10 || out == last)
                    {
                        return false;
                    }
                    *out++ = decimal(data + end, len);
                    // 分割して読む場合は、消費していない部分を次回に渡す。
                    // 最後の値がファイル末尾なら、埋め草で見つけた区切りは数えない。
                    if constexpr (!Last)
                    {
                        if (out == last)
                        {
                            carry_ = size - std::min(std::size_t{start}, size);
                            std::memmove(data, data + size - carry_, carry_);
                            return true;
                        }
                    }
                }
            }
            if (eof_)
            {
                carry_ = 0;
                return out == last;
            }
            // 次の64バイトにかかる数と、まだ走査していない末尾を次回に回す。
            carry_ = size - start;
            if (carry_ > 10 + 63)
            {
                return false;
            }
            std::memmove(data, data + start, carry_);
        }
#else
        if constexpr (std::is_same_v<T, std::uint32_t>)
        {
            return input_.read(values);
        }
        else
        {
            std::uint32_t temp[2048];
            while (!values.empty())
            {
                auto size = std::min(values.size(), std::size_t{2048});
                if (!input_.read({temp, size}))
                {
                    return false;
                }
                std::copy_n(temp, size, values.begin());
                values = values.subspan(size);
            }
            return true;
        }
#endif
    }
};

// 全データを一度に受け取る場合。AVX2版は次回への持ち越し処理を省く。
inline bool read_values(std::span<std::uint32_t> values)
{
    return Reader{}.read<true>(values);
}

// small は8桁、large は16桁以内の非負整数専用。各出力先に16バイト以上の余裕を取る。
struct DecimalChunks
{
    char table[40004]{};
    constexpr DecimalChunks()
    {
        for (unsigned i = 0; i < 10000; ++i)
        {
            unsigned x = i;
            for (int j = 3; j >= 0; --j)
            {
                table[4 * i + j] = static_cast<char>('0' + x % 10);
                x /= 10;
            }
        }
    }
    char *four(char *out, std::uint32_t x) const
    {
        std::memcpy(out, table + 4 * x, 4);
        return out + 4;
    }
    char *head(char *out, std::uint32_t x) const
    {
        const auto length = 1 + (x >= 10) + (x >= 100) + (x >= 1000);
        // 先頭の0を飛ばす。余分に書いた最大3文字は次の出力で上書きする。
        std::memcpy(out, table + 4 * x + 4 - length, 4);
        return out + length;
    }
    char *small(char *out, std::uint32_t x) const
    {
        if (x < 10000)
        {
            return head(out, x);
        }
        return four(head(out, x / 10000), x % 10000);
    }
    char *large(char *out, std::uint64_t x) const
    {
        if (x < 100'000'000)
        {
            return small(out, static_cast<std::uint32_t>(x));
        }
        const std::uint32_t low = x % 100'000'000;
        return four(four(small(out, static_cast<std::uint32_t>(x / 100'000'000)), low / 10000), low % 10000);
    }
};
}

#endif


#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <ranges>

int main()
{
    unsigned n, q;
    if (std::scanf("%u%u", &n, &q) != 2)
    {
        return 0;
    }
    auto values = std::make_unique_for_overwrite<std::uint32_t[]>(n + 3 * q);
    auto *triples = values.get() + n;
    if (!verify_unsigned_batch::read_values({values.get(), n + 3 * q}))
    {
        return 0;
    }
    const auto queries = std::views::iota(std::uint32_t{}, q) |
                         std::views::transform(
                             [&](std::uint32_t i)
                             {
                                 return sirkit::RangeUpperBoundQuery<std::uint32_t>{
                                     triples[3 * i], triples[3 * i + 1], triples[3 * i + 2]};
                             });
    const auto answers = sirkit::offline_range_count_sum_leq({values.get(), n}, queries);

    // N <= 500000、値 <= 10^9 なので、個数は6桁、和は15桁以内。
    static constexpr verify_unsigned_batch::DecimalChunks digits;
    constexpr std::size_t kBlock = 128 * 1024;
    auto buffer = std::make_unique_for_overwrite<char[]>(kBlock + 32);
    char *out = buffer.get();
    const auto flush = [&]
    {
        const auto size = static_cast<std::size_t>(out - buffer.get());
        out = buffer.get();
        return std::fwrite(out, 1, size, stdout) == size;
    };
    for (const auto [count, sum] : answers)
    {
        if (out >= buffer.get() + kBlock && !flush())
        {
            return 1;
        }
        out = digits.small(out, count);
        *out++ = ' ';
        out = digits.large(out, static_cast<std::uint64_t>(sum));
        *out++ = '\n';
    }
    return flush() ? 0 : 1;
}
