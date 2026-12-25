#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: a06dcccb4a373da4ed89e79c071e6e3d5e5d8dc4696f4f6083f7838ce84d6224
// Verify: https://atcoder.jp/contests/abc149/tasks/abc149_e
// Submission: https://atcoder.jp/contests/abc149/submissions/81631078

// Library: Algorithm/Pair_Sum_Order.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（単調行列の選択）: https://doi.org/10.1016/0020-0190(85)90123-1
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/pair_sum_order.md
//
// API一覧
// PairSumOrder(values): i<jの和を扱う。PairSumOrder(left,right): 各列から一つ選んだ和を扱う。
// 各列はint64_tで長さはUINT32_MAX以下。同値も添字で区別。総要素数Nに対し構築O(N+1)時間・領域。
// size()/empty(): 組の総数と空判定。sorted_left()/sorted_right(): 昇順の入力列の参照。各O(1)。
// count_below(x)/count_at_most(x)/count_equal(x): x未満、以下、等しい和の個数。O(N+1)時間、O(1)追加領域。
// kth_smallest(rank)/kth_largest(rank): 昇順・降順のrank番目の和。最大64回の二分探索と範囲検査、O(1)追加領域。
// kth_smallest_fast(rank)/kth_largest_fast(rank): 単調行列と二分探索を使い分ける。O(N+1)時間・追加領域。
// sum_smallest(k)/sum_largest(k): 小さい方・大きい方からk組の合計。k=0なら0。O(N+1)時間・追加領域。
// 順位は1始まり。順位・個数が範囲外ならnullopt。返す値がint64_tに収まらないとoverflow_error。
// 個数は数学的な和で比較する。コピーは独立、移動元は空。
//
// [同梱の単調行列の順位選択]
// sorted_matrix_select(h,w,rank,at,less={}): 全マスを重複込みで並べたときの0始まりのrank番目を返す。範囲外はnullopt。
// sorted_matrix_equal_range(h,w,value,at,less={}): valueと同値のマスが占める半開区間を返す。
// at(i,j)は0始まり。各行と各列はlessの順に整列済みとする。各辺長はUINT32_MAX以下。
// 参照・比較・コピーが定数時間なら最悪O(h+w+1)時間。追加領域は選択がO(h+w+1)、順位区間がO(1)。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>
#include <memory>
#include <numeric>
#include <span>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SORTED_MATRIX_SELECTION_DEFINED
#define SIRKIT_SORTED_MATRIX_SELECTION_DEFINED
namespace detail {
inline std::uint64_t sorted_matrix_size(std::size_t h, std::size_t w)
{
#ifndef SKIP_RUNTIME_CHECKS
    constexpr auto limit = std::numeric_limits<std::uint32_t>::max();
    if (h > limit || w > limit) throw std::length_error("sorted matrix too large");
#endif
    return std::uint64_t(h) * w;
}

template<class It, class Less>
void matrix_nth(It first, It last, It nth, std::size_t budget, Less &less)
{
    using T = std::iter_value_t<It>;
    while (last - first > 24)
    {
        const auto n = static_cast<std::size_t>(last - first);
        It out = first;
        if (budget >= n)
        {
            budget -= n;
            It mid = first + n / 2;
            if (less(*mid, *first)) std::iter_swap(mid, first);
            if (less(last[-1], *mid)) std::iter_swap(last - 1, mid);
            if (less(*mid, *first)) std::iter_swap(mid, first);
            out = mid;
        }
        else
        {
            // A bad series of cheap pivots cannot spend more than the initial budget.
            for (auto group = first; last - group >= 5; group += 5)
            {
                std::sort(group, group + 5, std::ref(less));
                std::iter_swap(out++, group + 2);
            }
            auto mid = first + (out - first) / 2;
            matrix_nth(first, out, mid, 0, less);
            out = mid;
        }
        const T pivot = *out;
        auto lo = std::partition(first, last, [&](const T &x) { return less(x, pivot); });
        if (nth < lo)
        {
            last = lo;
            continue;
        }
        auto hi = std::partition(lo, last, [&](const T &x) { return !less(pivot, x); });
        if (nth < hi) return;
        first = hi;
    }
    std::sort(first, last, std::ref(less));
}
} // namespace detail

template<class At, class Less = std::less<>>
auto sorted_matrix_select(std::size_t h, std::size_t w, std::uint64_t rank, At &&at, Less less = {})
    -> std::optional<std::decay_t<decltype(at(h, w))>>
{
    using T = std::decay_t<decltype(at(h, w))>;
    using Size = std::uint64_t;
    const Size count = detail::sorted_matrix_size(h, w);
    if (rank >= count) return std::nullopt;

    // The nearest corner contains a rectangle with the same rank from that end.
    const Size back = count - 1 - rank;
    const auto side = std::min(rank, back) + 1;
    const auto rows = std::min<Size>(h, side), cols = std::min<Size>(w, side);
    const auto top = rank > back ? h - rows : 0;
    const auto left = rank > back ? w - cols : 0;
    if (rank > back) rank = rows * cols - 1 - back;
    // A constant row (or column) certifies the entire corresponding rank block.
    const auto row = top + rank / cols, col = left + rank / rows;
    if (!less(at(row, left), at(row, left + cols - 1))) return at(row, left);
    if (!less(at(top, col), at(top + rows - 1, col))) return at(top, col);
    const bool flip = rows > cols;

    std::vector<T> candidates;
    auto solve = [&](auto &self, Size m, Size n, Size a, Size b, Size di, Size dj) -> std::pair<T, T> {
        auto cell = [&](Size i, Size j) -> T {
            return flip ? at(top + j * dj, left + i * di) : at(top + i * di, left + j * dj);
        };
        if (m == 1) return {cell(0, a), cell(0, b)};
        const bool wide = n >= 2 * m;
        const auto p = wide ? m : (m + 1) / 2, q = (n + 1) / 2;
        // For any threshold, area*s - loss <= t <= area*s (sample count s, full count t).
        const auto loss = wide ? m : 2 * (p + q) - 1;
        const Size area = wide ? 2 : 4;
        const auto upper = (b + loss) / area;
        auto [lo, hi] = self(self, p, q, a / area, std::min(upper, p * q - 1), wide ? di : 2 * di, 2 * dj);
        if (upper >= p * q) hi = cell(m - 1, n - 1);
        if (!less(lo, hi)) return {lo, lo};

        candidates.clear();
        // Reuse one buffer on the way up. Avoid a full-size allocation if
        // many values coincide or the implicit matrix is extremely large.
        if (!candidates.capacity()) candidates.reserve(std::min<Size>(3 * std::min(rows, cols), 1 << 20));
        Size before = 0, l = n, r = n;
        const Size block = n / m;
        if (block >= 8)
        {
            for (Size i = 0; i < m; ++i)
            {
                auto boundary = [&](Size end, auto before_cut) {
                    while (end > block && !before_cut(cell(i, end - block - 1))) end -= block;
                    Size start = end > block ? end - block : 0;
                    while (start < end)
                    {
                        const Size mid = (start + end) / 2;
                        if (before_cut(cell(i, mid))) start = mid + 1;
                        else end = mid;
                    }
                    return end;
                };
                l = boundary(l, [&](const T &v) { return !less(lo, v); });
                r = boundary(r, [&](const T &v) { return less(v, hi); });
                before += l;
                for (Size j = l; j < r; ++j) candidates.push_back(cell(i, j));
            }
        }
        else
        {
            for (Size i = 0; i < m; ++i)
            {
                while (r && !less(cell(i, r - 1), hi)) --r;
                l = r;
                while (l)
                {
                    T v = cell(i, l - 1);
                    if (!less(lo, v)) break;
                    candidates.push_back(std::move(v));
                    --l;
                }
                before += l;
            }
        }
        auto finish = [&](auto select) {
            auto pick = [&](Size k) -> T {
                if (k < before) return lo;
                if (k - before >= candidates.size()) return hi;
                return select(static_cast<std::size_t>(k - before));
            };
            const T first = pick(a);
            return std::pair<T, T>{first, a == b ? first : pick(b)};
        };

        if constexpr (std::is_integral_v<T> && !std::is_same_v<T, bool> && std::is_same_v<Less, std::less<>>)
        {
            if (candidates.size() >= 768)
            {
                // One radix pass narrows both selections. Subtraction in U also
                // measures the distance correctly across the signed zero.
                using U = std::make_unsigned_t<T>;
                const int shift = std::max(0, int(std::bit_width(U(U(hi) - U(lo)))) - 9);
                auto key = [&](T value) -> std::size_t { return U(U(value) - U(lo)) >> shift; };
                std::array<std::size_t, 512> frequency{};
                for (T v : candidates) ++frequency[key(v)];
                return finish([&](std::size_t k) {
                    std::size_t digit = 0;
                    while (frequency[digit] <= k) k -= frequency[digit++];
                    if (!shift) return T(U(U(lo) + digit));
                    auto first = candidates.begin();
                    auto last = std::partition(first, candidates.end(), [&](T v) { return key(v) == digit; });
                    detail::matrix_nth(first, last, first + k, 3 * frequency[digit], less);
                    return candidates[k];
                });
            }
        }
        auto first = candidates.begin();
        return finish([&](std::size_t k) -> T {
            const auto nth = candidates.begin() + k;
            detail::matrix_nth(first, candidates.end(), nth, 3 * (candidates.end() - first), less);
            first = nth + 1;
            return *nth;
        });
    };
    return solve(solve, std::min(rows, cols), std::max(rows, cols), rank, rank, 1, 1).first;
}

template<class T, class At, class Less = std::less<>>
std::pair<std::uint64_t, std::uint64_t> sorted_matrix_equal_range(
    std::size_t h, std::size_t w, const T &value, At &&at, Less less = {})
{
    if (!detail::sorted_matrix_size(h, w)) return {};
    std::size_t l = w, r = w;
    std::uint64_t first = 0, last = 0;
    for (std::size_t i = 0; i < h; ++i)
    {
        while (l && !less(at(i, l - 1), value)) --l;
        while (r > l && less(value, at(i, r - 1))) --r;
        first += l;
        last += r;
    }
    return {first, last};
}
#endif

#ifndef SIRKIT_PAIR_ORDER_SORT_DEFINED
#define SIRKIT_PAIR_ORDER_SORT_DEFINED
namespace detail {
template <class T>
bool try_pair_frequency_sort(std::vector<T> &values)
{
    // Sparse keys across many bytes can make a full radix pass expensive.
    // Try a bounded frequency table first. Failure leaves the input intact.
    struct Entry
    {
        T key;
        std::uint32_t count;
    };
    std::array<Entry, 1024> table{};
    std::array<std::size_t, 256> slots;
    std::size_t used = 0;
    const auto slot = [](T x) {
        std::uint64_t v = x;
        v ^= v >> 29;
        v *= 0x9e3779b97f4a7c15ULL;
        return v >> 54;
    };
    for (T x : values)
    {
        auto j = slot(x);
        for (unsigned probe = 0; probe < 8 && table[j].count && table[j].key != x; ++probe)
            j = (j + 1) % table.size();
        auto &entry = table[j];
        if (!entry.count)
        {
            if (used == slots.size()) return false;
            slots[used++] = j;
            entry.key = x;
        }
        else if (entry.key != x) return false;
        ++entry.count;
    }
    std::sort(slots.begin(), slots.begin() + used,
              [&](auto x, auto y) { return table[x].key < table[y].key; });
    auto dest = values.begin();
    for (std::size_t i = 0; i < used; ++i)
    {
        const auto &entry = table[slots[i]];
        dest = std::fill_n(dest, entry.count, entry.key);
    }
    return true;
}

// All callers enforce n <= UINT32_MAX. Unsigned offsets from the smallest
// key stay ordered even when subtracting across both signed endpoints.
template <class T>
void sort_pair_values(std::vector<T> &values)
{
    using U = std::make_unsigned_t<T>;
    if (std::is_sorted(values.begin(), values.end())) return;
    if (std::is_sorted(values.rbegin(), values.rend()))
    {
        std::reverse(values.begin(), values.end());
        return;
    }
    const auto n = values.size();
    if (n < 1024)
    {
        std::sort(values.begin(), values.end());
        return;
    }
    if (try_pair_frequency_sort(values)) return;
    const U low = U(*std::min_element(values.begin(), values.end()));
    U changed = 0;
    for (T x : values) changed |= U(U(x) - low);
    auto buffer = std::make_unique_for_overwrite<T[]>(n);
    T *from = values.data(), *to = buffer.get();
    for (int shift = 0; shift < std::numeric_limits<U>::digits; shift += 8)
    {
        if (!((changed >> shift) & 255)) continue;
        const auto digit = [=](T x) { return (U(U(x) - low) >> shift) & 255; };
        std::array<std::uint32_t, 256> offsets{};
        for (std::size_t j = 0; j < n; ++j) ++offsets[digit(from[j])];
        std::uint32_t total = 0;
        for (auto &x : offsets)
        {
            total += x;
            x = total - x;
        }
        for (std::size_t j = 0; j < n; ++j) to[offsets[digit(from[j])]++] = from[j];
        std::swap(from, to);
    }
    if (from != values.data()) std::copy_n(from, n, values.begin());
}
} // namespace detail
#endif

#ifndef SIRKIT_PAIR_SUM_ORDER_DEFINED
#define SIRKIT_PAIR_SUM_ORDER_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline constexpr auto kMinimumPairSum = std::numeric_limits<std::int64_t>::min();
inline constexpr auto kMaximumPairSum = std::numeric_limits<std::int64_t>::max();

inline void ValidatePairSumLength(std::uint64_t length)
{
    if (length > std::numeric_limits<std::uint32_t>::max())
    {
        throw std::length_error("PairSumOrder: input is too long");
    }
}

inline auto CopyAndSortPairSumInput(std::span<const std::int64_t> values)
{
    ValidatePairSumLength(values.size());
    std::vector<std::int64_t> result(values.begin(), values.end());
    const auto n = result.size();
    if (n >= 1024 && result[1] == result[n / 2 + 1] && result[1] == result[n - 2])
    {
        const auto key = result[1];
        result.erase(std::remove(result.begin(), result.end(), key), result.end());
        sort_pair_values(result);
        result.insert(std::lower_bound(result.begin(), result.end(), key), n - result.size(), key);
    }
    else sort_pair_values(result);
    return result;
}

[[nodiscard]] inline std::int64_t ClampPairSum(std::int64_t a, std::int64_t b) noexcept
{
    if (a > 0 && b > kMaximumPairSum - a)
    {
        return kMaximumPairSum;
    }
    if (a < 0 && b < kMinimumPairSum - a)
    {
        return kMinimumPairSum;
    }
    return a + b;
}

// A pair sum needs 65 signed bits. Accumulate contributions modulo 2^128.
// A total outside int64_t cannot wrap into the int64_t range:
// at most (2^32-1)^2 pairs, each of absolute value at most 2^64.
struct PairSumWide
{
    using U = std::uint64_t;
    U lo, hi;
    PairSumWide(std::int64_t x = 0) : lo(x), hi(U(0) - (x < 0)) {}
    PairSumWide(U l, U h) : lo(l), hi(h) {}

    friend bool operator<(PairSumWide x, PairSumWide y)
    {
        return x.hi == y.hi ? x.lo < y.lo : std::int64_t(x.hi) < std::int64_t(y.hi);
    }
    friend PairSumWide operator+(PairSumWide x, PairSumWide y)
    {
        return {x.lo + y.lo, x.hi + y.hi + (x.lo + y.lo < x.lo)};
    }
    friend PairSumWide operator*(PairSumWide x, U count)
    {
#if (defined(__GNUC__) || defined(__clang__)) && defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        const U high = static_cast<U>((static_cast<__uint128_t>(x.lo) * count) >> 64);
#else
        const U a = std::uint32_t(x.lo), b = x.lo >> 32;
        const U c = std::uint32_t(count), d = count >> 32;
        const U mid = b * c + ((a * c) >> 32);
        const U high = b * d + (mid >> 32) + ((a * d + std::uint32_t(mid)) >> 32);
#endif
        return {x.lo * count, x.hi * count + high};
    }
    std::int64_t narrow() const
    {
        const auto value = static_cast<std::int64_t>(lo);
        if (hi != U(0) - (value < 0))
            throw std::overflow_error("PairSumOrder: result does not fit in int64_t");
        return value;
    }
};

} // namespace reinsirk::detail

class PairSumOrder
{
    std::vector<std::int64_t> left_, right_;
    // A Cartesian product with itself shares storage but still counts the diagonal.
    bool within_, shared_;

    // Nonzero only for equal positive strides with representable endpoint sums.
    std::uint64_t stride_ = 0;

    // For dense integer ranges store cumulative frequencies, including gaps.
    std::vector<std::uint32_t> left_counts_, right_counts_;

    static std::uint64_t width(std::span<const std::int64_t> a) noexcept
    {
        return std::uint64_t(a.back()) - std::uint64_t(a.front());
    }

    static std::vector<std::uint32_t> cumulative(std::span<const std::int64_t> a)
    {
        using U = std::uint64_t;
        std::vector<std::uint32_t> counts(width(a) + 1);
        for (auto x : a) ++counts[U(x) - U(a.front())];
        std::partial_sum(counts.begin(), counts.end(), counts.begin());
        return counts;
    }

    void prepare_counts()
    {
        const auto cols = sorted_right();
        if (left_.empty() || cols.empty()) return;
        if (detail::ClampPairSum(left_.front(), cols.front()) == detail::kMinimumPairSum ||
            detail::ClampPairSum(left_.back(), cols.back()) == detail::kMaximumPairSum) return;
        if (width(left_) <= left_.size() / 2 && width(cols) <= cols.size() / 2)
        {
            left_counts_ = cumulative(left_);
            if (!shared_) right_counts_ = cumulative(cols);
            return;
        }
        detect_progressions();
    }

    template <bool Inclusive>
    std::uint64_t dense_count(std::int64_t bound) const noexcept
    {
        using U = std::uint64_t;
        const auto first = left_.front() + sorted_right().front();
        if (bound < first || (!Inclusive && bound == first)) return 0;
        const U limit = (U(bound) - U(first) - !Inclusive);
        return count_offsets(limit, left_counts_, shared_ ? left_counts_ : right_counts_);
    }

    std::uint64_t count_offsets(std::uint64_t limit, std::span<const std::uint32_t> a,
                                std::span<const std::uint32_t> b) const noexcept
    {
        using U = std::uint64_t;
        if (a.size() > b.size()) std::swap(a, b);
        if (limit >= a.size() + b.size() - 2) return size();
        // Indices with i + j <= limit. Whole rows come before partial rows.
        const U full = limit + 2 > b.size() ? limit + 2 - b.size() : 0;
        const U end = std::min<U>(a.size(), limit + 1);
        U prev = full ? a[full - 1] : 0;
        U total = prev * b.back();
        for (U i = full; i < end; ++i)
        {
            total += (a[i] - prev) * b[limit - i];
            prev = a[i];
        }
        return within_ ? (total - a[limit / 2]) / 2 : total;
    }

    void detect_progressions() noexcept
    {
        using U = std::uint64_t;
        const auto cols = sorted_right();
        if (left_.size() < 2 || cols.size() < 2) return;
        const U step = U(left_[1]) - U(left_[0]);
        if (step == 0 || U(cols[1]) - U(cols[0]) != step) return;
        const auto regular = [step](std::span<const std::int64_t> a) {
            for (std::size_t i = 1; i < a.size(); ++i)
                if (U(a[i]) - U(a[i - 1]) != step) return false;
            return true;
        };
        if (regular(left_) && (shared_ || regular(cols))) stride_ = step;
    }

    template <bool Inclusive>
    std::uint64_t progression_count(std::int64_t bound) const noexcept
    {
        using U = std::uint64_t;
        const auto cols = sorted_right();
        const auto first = left_.front() + cols.front();
        if (bound < first || (!Inclusive && bound == first)) return 0;
        // i + j <= limit. Full rows precede a staircase of decreasing widths.
        const U limit = (U(bound) - U(first) - !Inclusive) / stride_;
        const U n = left_.size(), m = cols.size();
        if (limit >= n + m - 2) return size();
        const U full = limit + 2 > m ? limit + 2 - m : 0;
        const U partial = std::min(n, limit + 1) - full;
        const U total = full * m + partial * (limit + 1 - full) - partial * (partial - 1) / 2;
        if (!within_) return total;
        // Remove the diagonal and divide the two orientations of each pair.
        return (total - (limit / 2 + 1)) / 2;
    }

    static bool regular_gaps(std::span<const std::int64_t> a) noexcept
    {
        if (a.size() < 64) return false;
        a = a.subspan((a.size() - 64) / 2, 64);
        if (a[0] == a[31] && a[32] == a[63]) return false;
        unsigned changes = 0;
        U prev = 0;
        for (std::size_t j = 5; j < 64; ++j)
        {
            const U gap = (U(a[j]) - U(a[j - 1])) - (U(a[j - 4]) - U(a[j - 5]));
            changes += gap != prev;
            prev = gap;
        }
        return changes < 30;
    }

    template <bool Inclusive, bool Within>
    static std::uint64_t count_pairs(std::span<const std::int64_t> rows,
                                     std::span<const std::int64_t> columns,
                                     std::int64_t bound) noexcept
    {
        using U = std::uint64_t;
        constexpr auto lo = std::numeric_limits<std::int64_t>::min();
        constexpr auto hi = std::numeric_limits<std::int64_t>::max();
        if (rows.empty()) return 0;

        // Remove rows for which bound - row would not fit. They are either
        // completely full or completely empty, including for strict comparison.
        std::size_t i = 0;
        std::size_t n = rows.size(), end = columns.size();
        U answer = 0;
        if (bound >= 0 && rows.front() < bound - hi)
        {
            i = std::lower_bound(rows.begin(), rows.end(), bound - hi) - rows.begin();
            answer = U(i) * end;
            if constexpr (Within) answer -= U(i) * (i + U(1)) / 2;
        }
        if (bound < 0 && rows.back() > bound - lo)
            n = std::upper_bound(rows.begin(), rows.end(), bound - lo) - rows.begin();
        const auto fits = [](std::int64_t x, std::int64_t limit) {
            if constexpr (Inclusive) return x <= limit;
            else return x < limit;
        };

        // For very unequal lengths, search backwards exponentially. A row
        // costs O(1 + log(1 + d)) when the column boundary moves d places.
        if constexpr (!Within)
        {
            if (end / rows.size() >= 16)
            {
                for (; i < n && end; ++i)
                {
                    const auto limit = bound - rows[i];
                    std::size_t step = 1, last = end;
                    while (!fits(columns[end - step], limit))
                    {
                        last = end - step;
                        if (step > end / 2)
                        {
                            step = end;
                            break;
                        }
                        step *= 2;
                    }
                    end = std::partition_point(columns.begin() + (end - step), columns.begin() + last,
                        [&](auto v) { return fits(v, limit); }) - columns.begin();
                    answer += end;
                }
                return answer;
            }
        }

        // Skip a long initial run of empty columns or full rows in logarithmic time.
        if (i < n && end >= 64 && !fits(columns[end - 64], bound - rows[i]))
        {
            const auto limit = bound - rows[i];
            end = std::partition_point(columns.begin(), columns.begin() + (end - 64),
                [&](auto v) { return fits(v, limit); }) - columns.begin();
        }
        if (end && n - i >= 64 && fits(columns[end - 1], bound - rows[i + 63]))
        {
            const auto last = std::partition_point(rows.begin() + (i + 64), rows.begin() + n,
                [&](auto v) { return fits(columns[end - 1], bound - v); }) - rows.begin();
            const auto stop = Within ? std::min<std::size_t>(last, end) : std::size_t(last);
            if (stop <= i) return answer;
            answer += U(stop - i) * end;
            if constexpr (Within) answer -= U(stop - i) * (U(i) + stop + 1) / 2;
            i = stop;
        }
        // Regularly changing gaps make the ordinary two-pointer loop predictable.
        // Only the traversal changes. Long flat stretches still use block skips.
        if (regular_gaps(rows) && (Within || regular_gaps(columns)))
        {
            if (end == 0) return answer;
            // Stop before the first empty row. The first eligible column
            // then serves as a sentinel in every remaining row.
            std::size_t lo = i, hi = n;
            while (lo < hi)
            {
                const auto mid = std::midpoint(lo, hi);
                const auto first = Within ? mid + 1 : 0;
                if (first < end && fits(columns[first], bound - rows[mid])) lo = mid + 1;
                else hi = mid;
            }
            n = lo;
            for (; i < n; ++i)
            {
                while (!fits(columns[end - 1], bound - rows[i])) --end;
                answer += end - (Within ? i + 1 : 0);
            }
            return answer;
        }
        while (i < n && end > (Within ? i + 1 : 0))
        {
            const auto limit = bound - rows[i];
            if (end >= 64 && !fits(columns[end - 64], limit))
            {
                end -= 64;
                continue;
            }
            if (n - i >= 64 && fits(columns[end - 1], bound - rows[i + 63]))
            {
                const auto take = Within ? std::min<std::size_t>(64, end - i - 1) : 64;
                answer += U(take) * end;
                if constexpr (Within) answer -= U(take) * (2 * U(i) + take + 1) / 2;
                i += take;
                continue;
            }
            // A step takes a row prefix or drops a column. The group cannot
            // cross the diagonal or a matrix edge even if all steps agree.
            auto steps = std::min<std::size_t>(64, std::min(n - i, Within ? end - i - 1 : end));
            do
            {
                const bool ok = fits(columns[end - 1], bound - rows[i]);
                answer += ok ? end - (Within ? i + 1 : 0) : 0;
                i += ok;
                end -= !ok;
            } while (--steps);
        }
        return answer;
    }

    template <bool Inclusive>
    [[nodiscard]] std::uint64_t count(std::int64_t bound) const noexcept
    {
        if (!left_counts_.empty()) return dense_count<Inclusive>(bound);
        if (stride_) return progression_count<Inclusive>(bound);
        if (within_) return count_pairs<Inclusive, true>(left_, left_, bound);
        const auto cols = sorted_right();
        if (left_.size() > cols.size()) return count_pairs<Inclusive, false>(cols, left_, bound);
        return count_pairs<Inclusive, false>(left_, cols, bound);
    }

    using I = std::int64_t;
    using U = std::uint64_t;
    using Wide = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::PairSumWide;

    // Inspect adjacent gaps only to choose the traversal.
    static bool few_changes(std::span<const I> v) noexcept
    {
        unsigned changes = 0;
        for (std::size_t j = 0; j < 32; ++j)
        {
            const auto i = (v.size() - 1) / 32 * j;
            changes += v[i] != v[i + 1];
        }
        return changes < 8;
    }

    // Exponential search costs O(log(length+1)) even in a much larger range.
    template <class Iterator>
    static std::size_t run_size(Iterator first, std::size_t n) noexcept
    {
        std::size_t step = 1;
        while (step < n && first[step] == *first) step *= 2;
        const auto end = first + std::min(step, n);
        return std::partition_point(first + step / 2, end, [&](I x) { return x == *first; }) - first;
    }

    U count_equal_shared(I target) const noexcept
    {
        // Restrict the active interval to representable target - x.
        auto a = sorted_left();
        if (target >= 0)
            a = a.subspan(std::lower_bound(a.begin(), a.end(), target - INT64_MAX) - a.begin());
        else
            a = a.first(std::upper_bound(a.begin(), a.end(), target - INT64_MIN) - a.begin());
        if (a.empty()) return 0;
        const auto end = std::upper_bound(a.begin(), a.end(), target - a.front());
        const auto begin = std::lower_bound(a.begin(), end, target - a.back());
        a = a.subspan(begin - a.begin(), end - begin);
        if (a.empty()) return 0;

        U total = 0;
        auto rest = a;
        if (a.size() >= 128 && few_changes(a))
        {
            if (a[3] != a.front() && a[a.size() - 4] != a.back())
                return count_at_most(target) - count_below(target);
            // Limit the cost if most remaining runs are singletons.
            for (std::size_t budget = a.size() / 32; budget && !rest.empty(); --budget)
            {
                const auto x = rest.front(), y = rest.back(), goal = target - x;
                if (x == y)
                {
                    if (y == goal) total += U(rest.size()) * (rest.size() - 1) / 2;
                    rest = {};
                    break;
                }
                const U p = (y <= goal ? run_size(rest.begin(), rest.size()) : 0);
                const U q = (y >= goal ? run_size(rest.rbegin(), rest.size()) : 0);
                total += p * q;
                rest = rest.subspan(p, rest.size() - p - q);
            }
            if (!rest.empty()) return count_at_most(target) - count_below(target);
        }
        // The strict and inclusive staircase walks both have d cells
        // left in their current row. Accumulate the difference in one pass.
        std::size_t l = 0, r = 0;
        for (std::size_t width = rest.size(); width > 1; --width)
        {
            const auto d = width - 1;
            const bool lt = rest[l + d] < target - rest[l];
            const bool le = rest[r + d] <= target - rest[r];
            total += (le ? U(d) : 0) - (lt ? U(d) : 0);
            l += lt;
            r += le;
        }
        if (within_) return total;
        if (target % 2) return total * 2;
        const auto [lo, hi] = std::equal_range(a.begin(), a.end(), target / 2);
        return total * 2 + (hi - lo);
    }

    // When the sorted sequence consists of long runs, search its distinct
    // values with their multiplicities. Abandon the attempt after O(n/64) runs.
    std::optional<I> select_runs(U rank) const
    {
        // A sum below min+max cannot use the maximum, and one above
        // cannot use the minimum. Bound both tails before building runs.
        const auto pairs = [&](U n) { return within_ ? n * (n - 1) / 2 : n * n; };
        const auto n = left_.size();
        if (rank > pairs(n - run_size(left_.rbegin(), n)) &&
            size() - rank >= pairs(n - run_size(left_.begin(), n)))
            return left_.front() + left_.back();
        struct Run { I value; U end; };
        std::vector<Run> runs;
        for (std::size_t i = 0; i < left_.size();)
        {
            if (runs.size() >= left_.size() / 64) return std::nullopt;
            i += run_size(left_.begin() + i, left_.size() - i);
            runs.push_back({left_[i - 1], i});
        }
        I lo = left_.front() * 2, hi = left_.back() * 2;
        while (lo < hi)
        {
            const auto mid = std::midpoint(lo, hi);
            auto j = runs.size();
            U prev = 0, total = 0;
            for (auto [x, end] : runs)
            {
                while (j && x + runs[j - 1].value > mid) --j;
                if (!j) break;
                const U count = runs[j - 1].end;
                total += (end - prev) * (count - (within_ && end <= count));
                prev = end;
            }
            if (total < (within_ ? 2 * rank : rank)) lo = mid + 1;
            else hi = mid;
        }
        return lo;
    }

    bool small_enough(U count) const noexcept
    {
        // The sum of up to 2*count individual factors fits, even before cancellation.
        const I limit = static_cast<I>((U(INT64_MAX) / 2) / count);
        const auto b = sorted_right();
        return std::min(left_.front(), b.front()) >= -limit && std::max(left_.back(), b.back()) <= limit;
    }

    template <class T>
    T select(U rank) const
    {
        auto a = sorted_left(), b = sorted_right();
        const auto len = std::max(a.size(), b.size()), rows = std::min(a.size(), b.size());
        const U from_end = size() - rank + 1;
        const U keep = std::min(rank, from_end) + within_;
        if constexpr (std::is_same_v<T, I>)
        {
            if (!within_)
            {
                if (a.front() == a.back()) return a.front() + b[(rank - 1) / a.size()];
                if (b.front() == b.back()) return a[(rank - 1) / b.size()] + b.front();
            }
            if (stride_ || !left_counts_.empty()) return *kth_smallest(rank);
            if (keep >= 32 && keep >= len / 32)
            {
                if (len <= 1024 || keep <= 4 * U(len) || len / rows >= 16)
                    return *kth_smallest(rank);
                if (few_changes(a) || (!shared_ && few_changes(b)))
                {
                    // At most margin pairs can involve a discarded low end,
                    // and likewise at the high end. A constant middle suffices.
                    const U margin = std::min(rank, from_end) - 1;
                    const U i = margin / 2 / b.size(), j = margin / 2 / a.size();
                    if (a[i] == a[a.size() - 1 - i] && b[j] == b[b.size() - 1 - j])
                        return a[i] + b[j];
                    if (shared_)
                    {
                        const auto result = select_runs(rank);
                        if (result) return *result;
                    }
                    return *kth_smallest(rank);
                }
                if (width(a) < a.size() * U(2) && width(b) < b.size() * U(2))
                {
                    const auto x = cumulative(a);
                    const auto y = shared_ ? std::vector<std::uint32_t>() : cumulative(b);
                    U lo = 0, hi = width(a) + width(b);
                    while (lo < hi)
                    {
                        const auto mid = (lo + hi) / 2;
                        if (count_offsets(mid, x, shared_ ? x : y) < rank) lo = mid + 1;
                        else hi = mid;
                    }
                    return a.front() + b.front() + I(lo);
                }
                if (std::max(width(a), width(b)) <= 8 * U(len)) return *kth_smallest(rank);
            }
        }
        const auto trim = [&](auto column) {
            if (column.size() <= keep) return column;
            return rank < from_end ? column.first(keep) : column.last(keep);
        };
        a = trim(a);
        b = trim(b);
        const U area = within_ ? U(a.size()) * (a.size() - 1) / 2 : U(a.size()) * b.size();
        const U index = rank < from_end ? rank - 1 : area - from_end;
        // Row i of the triangle starts with the pair (i,i+1). Repeat the
        // maximum at the right edge to make the table rectangular.
        return *sorted_matrix_select(a.size() - within_, b.size() - within_, index, [&](U i, U j) -> T {
            if (within_)
            {
                j += i + 1;
                if (j >= b.size()) return T(a.back()) + T(b.back());
            }
            return T(a[i]) + T(b[j]);
        });
    }

    template <class T>
    T total_prefix(U k, bool largest) const
    {
        const T threshold = select<T>(largest ? size() - k + 1 : k);
        const auto left = sorted_left(), right = sorted_right();
        const auto get = [largest](auto values, std::size_t i) -> T {
            return values[largest ? values.size() - i - 1 : i];
        };
        // Each contributing factor has at most k predecessors. In a single
        // sequence the factor itself cannot serve as a partner.
        const auto h = std::min<U>(left.size(), k + within_);
        const auto w = std::min<U>(right.size(), k + within_);
        const auto scaled = [](T x, U count) -> T {
            if constexpr (std::is_same_v<T, I>) return x * I(count);
            else return x * count;
        };
        T sum = 0;
        U pairs = 0, j = 0;
        for (U i = h; i-- > 0;)
        {
            const T x = get(left, i);
            for (; j < w; ++j)
            {
                const T y = get(right, j);
                if (!(largest ? threshold < x + y : x + y < threshold)) break;
                // Column j first qualifies at row i, so rows 0..i use y.
                if (!shared_) sum = sum + scaled(y, i + 1);
            }
            const U partners = j - (within_ && i < j);
            pairs += partners;
            sum = sum + scaled(x, partners);
        }
        // In a shared table both factors have identical multiplicities.
        // For i<j each pair contributes twice to the count but once to the sum.
        if (within_) pairs /= 2;
        else if (shared_) sum = sum + sum;
        return sum + scaled(threshold, k - pairs);
    }

    std::optional<I> total(U k, bool largest) const
    {
        if (!k) return 0;
        if (k > size()) return std::nullopt;
        if (small_enough(k)) return total_prefix<I>(k, largest);
        return total_prefix<Wide>(k, largest).narrow();
    }

public:
    explicit PairSumOrder(std::span<const std::int64_t> values)
        : left_(/*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CopyAndSortPairSumInput(values)), within_(true), shared_(true)
    {
        prepare_counts();
    }

    PairSumOrder(std::span<const std::int64_t> left, std::span<const std::int64_t> right)
        : left_(/*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CopyAndSortPairSumInput(left)),
          within_(false), shared_(left.data() == right.data() && left.size() == right.size())
    {
        if (!shared_) right_ = /*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CopyAndSortPairSumInput(right);
        prepare_counts();
    }

    PairSumOrder(const PairSumOrder &) = default;

    PairSumOrder(PairSumOrder &&other) noexcept
        : left_(std::move(other.left_)), right_(std::move(other.right_)), within_(other.within_), shared_(other.shared_),
          stride_(std::exchange(other.stride_, 0)), left_counts_(std::move(other.left_counts_)),
          right_counts_(std::move(other.right_counts_))
    {
        other.left_counts_.clear();
        other.right_counts_.clear();
        other.left_.clear();
        other.right_.clear();
    }

    PairSumOrder &operator=(PairSumOrder other) noexcept
    {
        left_.swap(other.left_);
        right_.swap(other.right_);
        std::swap(within_, other.within_);
        std::swap(shared_, other.shared_);
        std::swap(stride_, other.stride_);
        left_counts_.swap(other.left_counts_);
        right_counts_.swap(other.right_counts_);
        return *this;
    }

    [[nodiscard]] std::uint64_t size() const noexcept
    {
        const auto n = static_cast<std::uint64_t>(left_.size());
        if (within_)
        {
            return n < 2 ? 0 : n * (n - 1) / 2;
        }
        return n * sorted_right().size();
    }

    [[nodiscard]] std::span<const std::int64_t> sorted_left() const noexcept
    {
        return left_;
    }

    [[nodiscard]] std::span<const std::int64_t> sorted_right() const noexcept
    {
        if (shared_)
        {
            return left_;
        }
        return right_;
    }

    [[nodiscard]] std::uint64_t count_below(std::int64_t bound) const noexcept
    {
        return count<false>(bound);
    }

    [[nodiscard]] std::uint64_t count_at_most(std::int64_t bound) const noexcept
    {
        return count<true>(bound);
    }

    [[nodiscard]] std::uint64_t count_equal(std::int64_t target) const noexcept
    {
        if (shared_ && left_.size() >= 128 && !stride_ && left_counts_.empty() && !regular_gaps(left_))
            return count_equal_shared(target);
        return count_at_most(target) - count_below(target);
    }

    [[nodiscard]] std::optional<std::int64_t> kth_smallest(std::uint64_t rank) const
    {
        if (rank == 0 || rank > size())
        {
            return std::nullopt;
        }
        const auto columns = sorted_right();
        const auto first_column = within_ ? 1 : 0;
        const auto last_row = left_.size() - (within_ ? 2 : 1);
        auto left = /*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ClampPairSum(left_.front(), columns[first_column]);
        auto right = /*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ClampPairSum(left_[last_row], columns.back());
        if ((left == /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::kMinimumPairSum && count_below(left) >= rank) ||
            (right == /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::kMaximumPairSum && count_at_most(right) < rank))
        {
            throw std::overflow_error("PairSumOrder: sum does not fit in int64_t");
        }
        while (left < right)
        {
            const auto mid = std::midpoint(left, right);
            if (count_at_most(mid) < rank)
            {
                left = mid + 1;
            }
            else
            {
                right = mid;
            }
        }
        return left;
    }

    [[nodiscard]] std::optional<std::int64_t> kth_largest(std::uint64_t rank) const
    {
        const auto total = size();
        if (rank == 0 || rank > total)
        {
            return std::nullopt;
        }
        return kth_smallest(total - rank + 1);
    }

    [[nodiscard]] bool empty() const noexcept { return size() == 0; }

    [[nodiscard]] std::optional<std::int64_t> kth_smallest_fast(std::uint64_t rank) const
    {
        if (!rank || rank > size()) return std::nullopt;
        if (small_enough(1)) return select<I>(rank);
        const auto b = sorted_right();
        const auto length = std::max(left_.size(), b.size());
        if (std::min(width(sorted_left()), width(b)) <= 64 * U(length)) return kth_smallest(rank);
        return select<Wide>(rank).narrow();
    }

    [[nodiscard]] std::optional<std::int64_t> kth_largest_fast(std::uint64_t rank) const
    {
        if (!rank || rank > size()) return std::nullopt;
        return kth_smallest_fast(size() - rank + 1);
    }

    [[nodiscard]] std::optional<std::int64_t> sum_smallest(std::uint64_t k) const { return total(k, false); }
    [[nodiscard]] std::optional<std::int64_t> sum_largest(std::uint64_t k) const { return total(k, true); }
};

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


#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    std::size_t n{};
    std::uint64_t wanted{};
    verify_in >> n >> wanted;
    std::vector<std::int64_t> values(n);
    for (auto &value : values)
    {
        verify_in >> value;
    }
    const sirkit::PairSumOrder order(values, values);
    verify_out << *order.sum_largest(wanted) << '\n';
}
