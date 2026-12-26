#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 3a592485aa8f7f5499ff244eab2c9475d98ec06fa53977487f926f42a8148262
// Verify: https://atcoder.jp/contests/abc393/tasks/abc393_f
// Submission: https://atcoder.jp/contests/abc393/submissions/81667386

// Library: Algorithm/Rectangle_LIS.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（最初の値ごとのジャンプ列と分割位置、§2–3）: https://hexagonmath.org/2612.06589v1
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/rectangle_lis.md
//
// API一覧
// RectangleLISQuery{left,right,minimum,maximum}: 添字は 0 始まりの [left,right)、値は閉区間。
// rectangle_lis_lengths(values,queries): 各範囲に残った要素の狭義最長増加部分列の長さを入力順に返す。
// 値は符号付き 64 ビット。重複可。空範囲の答えは 0。添字は left<=right<=values.size()。
// 要素数 n、照会数 q、答えの総和 s、H=log(n+2) として O(nH³+qH²+q log(q+2)+sH+1) 時間。
// 作業領域は O((n+q+1)H²)。n は 2^30 以下。内部節点の番号は 32 ビットで、上限を超えると length_error。
// 値域を省くと全要素が対象。区間が空か minimum > maximum なら 0。元の列は変更しない。
//
// [同梱の静的区間の最長増加部分列]
// StaticRangeLIS(sequence): 整数を値型とする長さ既知のランダムアクセス範囲を前処理する。
// length(left, right): 0始まり半開区間[left,right)の狭義最長増加部分列の長さ。空区間なら0。
// 負数、重複、空列も可。通常版で添字が範囲外、またはleft>rightならout_of_range。
// 前処理O(N log²(N+1))時間・O(N log(N+1))領域、問い合わせO(1+log(N+1))時間。
// static_range_lis_lengths(sequence,ranges): 半開区間の組をまとめて照会し、入力順で長さを返す。
// O(1+N log²(N+1)+Q(1+log(N+1)))時間・O(N+Q+1)領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <numeric>
#include <ranges>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
#include <immintrin.h>
#endif
#include <functional>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_STATIC_RANGE_LIS_DEFINED
#define SIRKIT_STATIC_RANGE_LIS_DEFINED

namespace detail
{
inline constexpr unsigned kLisSmallProduct = 128;
inline constexpr std::size_t kLisScalarLeaf = 512;
inline constexpr std::size_t kLisVectorLeaf = 2048;

inline std::uint16_t StaticLisReplaceTails(std::uint16_t *first, std::uint16_t *last,
                                          std::uint16_t displaced = 0) noexcept
{
    for (; first != last; ++first)
    {
        const auto old = *first;
        *first = std::min(old, displaced);
        displaced = std::max(old, displaced);
    }
    return displaced;
}

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
[[gnu::target("avx2")]]
inline std::uint16_t StaticLisReplaceTailsAvx2(std::uint16_t *first, std::uint16_t *last) noexcept
{
    auto previous = _mm256_setzero_si256();
    const auto repeat_last = _mm256_set1_epi16(0x0f0e);
    for (; last - first >= 16; first += 16)
    {
        const auto input = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(first));
        auto prefix = _mm256_max_epu16(input, _mm256_slli_si256(input, 2));
        prefix = _mm256_max_epu16(prefix, _mm256_slli_si256(prefix, 4));
        prefix = _mm256_max_epu16(prefix, _mm256_slli_si256(prefix, 8));
        // 各128ビット内の最大値を求め、下半分の終端も上半分の前方最大値に含める。
        const auto bridge = _mm256_shuffle_epi8(_mm256_permute2x128_si256(prefix, prefix, 0x08), repeat_last);
        const auto before = _mm256_max_epu16(_mm256_slli_si256(prefix, 2), bridge);
        const auto displaced = _mm256_max_epu16(before, previous);
        _mm256_storeu_si256(reinterpret_cast<__m256i *>(first), _mm256_min_epu16(input, displaced));
        prefix = _mm256_max_epu16(prefix, bridge);
        const auto back = _mm256_shuffle_epi8(_mm256_permute2x128_si256(prefix, prefix, 0x11), repeat_last);
        previous = _mm256_max_epu16(previous, back);
    }
    return StaticLisReplaceTails(first, last, static_cast<std::uint16_t>(_mm256_extract_epi16(previous, 0)));
}
#endif

template <class Index>
inline void StaticLisLeafDeficits(std::span<const Index> permutation, std::span<Index> out, bool use_avx2)
{
    const auto n = permutation.size();
    std::array<std::uint16_t, kLisVectorLeaf> tails;
    std::fill_n(tails.begin(), n, std::uint16_t{0});
    std::fill(out.begin(), out.end(), static_cast<Index>(n));
    std::size_t end = 0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto value = static_cast<std::size_t>(permutation[i]);
        // tails[v]は、vが部分列の末尾候補に残る開始位置の上限（その位置を含まない）。
        tails[value] = static_cast<std::uint16_t>(i + 1);
        end = std::max(end, value + 1);
        const auto first = tails.data() + value + 1;
        const auto last = tails.data() + end;
        std::uint16_t displaced;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
        if (use_avx2)
        {
            displaced = StaticLisReplaceTailsAvx2(first, last);
        }
        else
#endif
        {
            (void)use_avx2;
            displaced = StaticLisReplaceTails(first, last);
        }
        if (displaced != 0)
        {
            out[displaced - 1] = static_cast<Index>(i);
        }
    }
}

// Bを隣接交換で整列した順に、Aの対応する列を交換する。行の順序を逆転させる交換だけを適用する。
template <class Index>
inline void StaticLisSmallProduct(std::span<const Index> a, std::span<const Index> b,
                                  std::span<Index> out)
{
    std::array<Index, kLisSmallProduct> inverse_a, order_b;
    const auto n = a.size();
    for (std::size_t i = 0; i < n; ++i)
    {
        inverse_a[a[i]] = static_cast<Index>(i);
        order_b[i] = b[i];
    }
    for (std::size_t i = 1; i < n; ++i)
    {
        const auto value = order_b[i];
        auto j = i;
        while (j != 0 && order_b[j - 1] > value)
        {
            order_b[j] = order_b[j - 1];
            const auto x = inverse_a[j - 1], y = inverse_a[j];
            inverse_a[j - 1] = std::max(x, y);
            inverse_a[j] = std::min(x, y);
            --j;
        }
        order_b[j] = value;
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        out[inverse_a[i]] = static_cast<Index>(i);
    }
}

// 順列pを D(i,j)=#{x>=i : p[x]<j} とみなしたときのmin-plus積。
template <class Index>
inline void StaticLisUnitProduct(std::span<const Index> a, std::span<const Index> b,
                                 std::span<Index> out, std::span<Index> work)
{
    const auto n = a.size();
    // 恒等順列はこの積の単位元。片側が恒等なら分割せずに済む。
    const auto identity = [](std::span<const Index> p) {
        for (std::size_t i = 0; i < p.size(); ++i)
        {
            if (p[i] != i)
            {
                return false;
            }
        }
        return true;
    };
    if (identity(a))
    {
        std::copy(b.begin(), b.end(), out.begin());
        return;
    }
    if (identity(b))
    {
        std::copy(a.begin(), a.end(), out.begin());
        return;
    }
    if (n <= kLisSmallProduct)
    {
        StaticLisSmallProduct(a, b, out);
        return;
    }
    const auto middle = n / 2;
    auto inverse_b = work.first(n), input_a = work.subspan(n, n), input_b = work.subspan(2 * n, n);
    auto row_origin = work.subspan(3 * n, n), column_origin = work.subspan(4 * n, n);
    // 小さい積は片方ずつ計算し、同じ作業領域を使い回す。
    const auto child_work = work.subspan(5 * n);
    std::size_t lower_row = 0, upper_row = middle;
    std::size_t lower_col = 0, upper_col = middle;
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto value = a[i];
        const bool upper = value >= middle;
        const auto j = upper ? upper_row++ : lower_row++;
        row_origin[j] = static_cast<Index>(i);
        input_a[j] = static_cast<Index>(value - upper * middle);
        inverse_b[b[i]] = static_cast<Index>(i);
    }
    for (std::size_t j = 0; j < n; ++j)
    {
        const bool upper = inverse_b[j] >= middle;
        const auto k = upper ? upper_col++ : lower_col++;
        column_origin[k] = static_cast<Index>(j);
        // 元の行へ直接書き、列順位の表とその引き直しを省く。
        input_b[inverse_b[j]] = static_cast<Index>(k - upper * middle);
    }

    StaticLisUnitProduct<Index>(input_a.first(middle), input_b.first(middle), out.first(middle), child_work);
    StaticLisUnitProduct<Index>(input_a.subspan(middle), input_b.subspan(middle), out.subspan(middle), child_work);
    auto lifted_column = input_a, lifted_row = input_b;
    for (std::size_t i = 0; i < middle; ++i)
    {
        const auto row = row_origin[i];
        const auto column = column_origin[out[i]];
        lifted_column[row] = column;
        lifted_row[column] = row;
    }
    for (std::size_t i = middle; i < n; ++i)
    {
        const auto row = row_origin[i];
        const auto column = column_origin[middle + out[i]];
        lifted_column[row] = column;
        lifted_row[column] = row;
    }

    // 各行で二つの部分積の差が正になる最初の列を右から追う。
    std::size_t delta = 0, col = n;
    for (std::size_t i = 0; i < n; ++i)
    {
        const bool lower = a[i] < middle;
        delta += lower != (lifted_column[i] < col);
        if (delta != 0)
        {
            for (;;)
            {
                const bool drop = (inverse_b[col - 1] < middle) == (lifted_row[col - 1] > i);
                if (delta <= static_cast<std::size_t>(drop))
                {
                    break;
                }
                delta -= drop;
                --col;
            }
        }
        const auto boundary = static_cast<Index>(delta == 0 ? n : col - 1);
        out[i] = lower ? std::min(lifted_column[i], boundary) : std::max(lifted_column[i], boundary);
    }
}

// 欠けた点は範囲外の行・列に補い、行と列に1点ずつを持つ形で積を計算する。
template <class Index>
inline void StaticLisPartialProduct(std::span<const Index> a, std::span<const Index> b,
                                    std::span<Index> result, std::span<Index> work)
{
    const auto n = a.size();
    auto a_columns = work.first(n), b_columns = work.subspan(n, n);
    std::fill(a_columns.begin(), a_columns.end(), 0);
    std::fill(b_columns.begin(), b_columns.end(), 0);
    std::size_t extra_rows = 0, extra_columns = 0;
    for (const auto c : a)
    {
        if (c == n)
        {
            ++extra_columns;
        }
        else
        {
            a_columns[c] = 1;
        }
    }
    for (const auto c : b)
    {
        if (c == n)
        {
            ++extra_rows;
        }
        else
        {
            b_columns[c] = 1;
        }
    }

    const auto extra = extra_rows + extra_columns;
    const auto width = n + extra;
    auto full_a = work.subspan(2 * n, width), full_b = work.subspan(2 * n + width, width);
    auto product = work.subspan(2 * n + 2 * width, width);
    std::iota(full_a.begin(), full_a.begin() + extra_rows, Index{0});
    auto write_a = extra_rows;
    std::size_t write_b = 0;
    for (std::size_t j = 0; j < n; ++j)
    {
        if (!a_columns[j])
        {
            full_a[write_a++] = static_cast<Index>(extra_rows + j);
        }
        if (!b_columns[j])
        {
            full_b[write_b++] = static_cast<Index>(j);
        }
    }
    std::size_t a_next = extra_rows + n, b_next = n;
    for (std::size_t i = 0; i < n; ++i)
    {
        full_a[write_a++] = static_cast<Index>(a[i] == n ? a_next++ : extra_rows + a[i]);
        full_b[write_b++] = static_cast<Index>(b[i] == n ? b_next++ : b[i]);
    }
    std::iota(full_b.begin() + write_b, full_b.end(), static_cast<Index>(n + extra_rows));

    StaticLisUnitProduct<Index>(full_a, full_b, product, work.subspan(2 * n + 3 * width));
    for (std::size_t i = 0; i < n; ++i)
    {
        result[i] = std::min(product[extra + i], static_cast<Index>(n));
    }
}

template <class Index>
inline void StaticLisDeficits(std::span<const Index> permutation, std::span<Index> out, std::span<Index> work,
                              std::span<Index> product_work, bool use_avx2)
{
    const auto n = permutation.size();
    if (n < 2)
    {
        std::fill(out.begin(), out.end(), static_cast<Index>(n));
        return;
    }
    if (n <= (use_avx2 ? kLisVectorLeaf : kLisScalarLeaf))
    {
        StaticLisLeafDeficits(permutation, out, use_avx2);
        return;
    }
    const auto middle = n / 2;
    auto groups = work.first(n), positions = work.subspan(n, n);
    auto part = work.subspan(2 * n, n);
    const auto child_work = work.subspan(3 * n);
    std::size_t lower = 0, upper = middle;
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto value = permutation[i];
        const bool high = value >= middle;
        const auto dest = high ? upper++ : lower++;
        groups[dest] = static_cast<Index>(value - high * middle);
        positions[dest] = static_cast<Index>(i);
    }
    StaticLisDeficits<Index>(groups.first(middle), part.first(middle), child_work, product_work, use_avx2);
    StaticLisDeficits<Index>(groups.subspan(middle), part.subspan(middle), child_work, product_work, use_avx2);
    // groupsで使った範囲は不要になったので下側の行に、子の作業領域は上側の行に再利用する。
    auto low = groups;
    auto high = child_work.first(n);
    std::iota(low.begin(), low.end(), Index{0});
    std::iota(high.begin(), high.end(), Index{0});
    for (std::size_t i = 0; i < middle; ++i)
    {
        low[positions[i]] = part[i] == middle ? static_cast<Index>(n) : positions[part[i]];
    }
    for (std::size_t i = middle; i < n; ++i)
    {
        high[positions[i]] = part[i] == n - middle ? static_cast<Index>(n) : positions[middle + part[i]];
    }
    StaticLisPartialProduct<Index>(low, high, out, product_work);
}

inline std::size_t StaticLisWorkspaceSize(std::size_t longest_component)
{
    if (longest_component > std::numeric_limits<std::size_t>::max() / 41)
    {
        throw std::length_error("StaticRangeLIS: workspace size");
    }
    return 41 * longest_component;
}

template <class Index>
inline std::vector<std::size_t> StaticLisBuildDeficits(std::span<const std::size_t> permutation)
{
    const auto n = permutation.size();
    std::vector<Index> perm(permutation.begin(), permutation.end()), result(n);
    Index seen_max = 0;
    std::size_t start = 0;
    std::vector<std::size_t> cuts{0};
    std::size_t largest = 0;
    // 最大順位が現在の位置に一致したら、そこまでの値が全て後続より小さい。
    for (std::size_t i = 0; i < n; ++i)
    {
        seen_max = std::max(seen_max, perm[i]);
        if (seen_max == i)
        {
            const auto end = i + 1;
            largest = std::max(largest, end - start);
            cuts.push_back(end);
            start = end;
        }
    }
    // 欠損の再帰には最大7N要素、順列に補完して積を取る領域には最大34N要素を用意する。
    const auto work = std::make_unique_for_overwrite<Index[]>(StaticLisWorkspaceSize(largest));
    auto workspace = std::span(work.get(), 7 * largest);
    auto product = std::span(work.get() + 7 * largest, 34 * largest);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
    const bool use_avx2 = __builtin_cpu_supports("avx2") != 0;
#else
    constexpr bool use_avx2 = false;
#endif
    for (std::size_t i = 1; i < cuts.size(); ++i)
    {
        const auto first = cuts[i - 1];
        const auto width = cuts[i] - first;
        auto group = std::span(perm).subspan(first, width);
        auto output = std::span(result).subspan(first, width);
        for (auto &value : group)
        {
            value -= static_cast<Index>(first);
        }
        StaticLisDeficits<Index>(group, output, workspace, product, use_avx2);
        for (auto &v : output)
        {
            v = static_cast<Index>(v == width ? n : first + v);
        }
    }
    return {result.begin(), result.end()};
}

inline std::vector<std::size_t> StaticLisDeficits(
    std::span<const std::size_t> permutation,
    std::size_t narrow_limit = std::numeric_limits<std::uint32_t>::max() / 2)
{
    if (permutation.size() <= narrow_limit)
    {
        return StaticLisBuildDeficits<std::uint32_t>(permutation);
    }
    return StaticLisBuildDeficits<std::size_t>(permutation);
}
template <class Sequence>
std::vector<std::size_t> StaticLisInputDeficits(const Sequence &values)
{
    using Index = std::size_t;
    const auto size = static_cast<Index>(std::ranges::size(values));
    using Difference = std::ranges::range_difference_t<const Sequence>;
    using Symbol = std::ranges::range_value_t<const Sequence>;
    const auto first = std::ranges::begin(values);
    const auto value_at = [&](Index i)
    {
        return static_cast<Symbol>(first[static_cast<Difference>(i)]);
    };
    std::vector<Index> permutation(size);
    bool is_permutation = false;
    if constexpr (sizeof(Symbol) <= sizeof(std::uintmax_t))
    {
        is_permutation = true;
        std::vector<bool> seen(size);
        for (Index i = 0; i < size; ++i)
        {
            const auto value = value_at(i);
            const auto rank = static_cast<std::uintmax_t>(value);
            if (rank >= size || seen[static_cast<Index>(rank)])
            {
                is_permutation = false;
                break;
            }
            seen[static_cast<Index>(rank)] = true;
            permutation[i] = static_cast<Index>(rank);
        }
    }
    if (!is_permutation)
    {
        std::vector<Index> order(size);
        std::iota(order.begin(), order.end(), Index{0});
        // 同値に出現順と逆の順位を付け、同じ値を複数選べないようにする。
        std::ranges::sort(order, [&](Index a, Index b)
                          {
                              const auto av = value_at(a), bv = value_at(b);
                              return av == bv ? a > b : av < bv;
                          });
        for (Index i = 0; i < size; ++i)
        {
            permutation[order[i]] = i;
        }
    }
    return StaticLisDeficits(permutation);
}
} // namespace detail

template <class Sequence>
    requires std::ranges::random_access_range<const Sequence> && std::ranges::sized_range<const Sequence> &&
             std::integral<std::ranges::range_value_t<const Sequence>>
std::vector<std::size_t> static_range_lis_lengths(
    const Sequence &values, std::span<const std::pair<std::size_t, std::size_t>> ranges)
{
    const auto n = static_cast<std::size_t>(std::ranges::size(values));
    const auto q = ranges.size();
    if (q == 0)
    {
        return {};
    }
#ifndef SKIP_RUNTIME_CHECKS
    for (const auto &[left, right] : ranges)
    {
        if (left > right || right > n)
        {
            throw std::out_of_range("static_range_lis_lengths: invalid interval");
        }
    }
#endif
    const auto points = detail::StaticLisInputDeficits(values);
    std::vector<std::size_t> result(q);
    if (std::ranges::all_of(points, [n](std::size_t column) { return column == n; }))
    {
        for (std::size_t i = 0; i < q; ++i)
        {
            result[i] = ranges[i].second - ranges[i].first;
        }
        return result;
    }

    std::vector<std::size_t> rows(n, n), head(n + 1, q), next(q);
    for (std::size_t row = 0; row < n; ++row)
    {
        const auto column = points[row];
        if (column < n)
        {
            rows[column] = row;
        }
    }
    for (std::size_t i = 0; i < q; ++i)
    {
        next[i] = std::exchange(head[ranges[i].second], i);
    }
    // 右端rを進めるたびに、列がr-1の点を追加する。行の集合は64ビットずつまとめる。
    std::vector<std::uint64_t> active(n / 64 + 1);
    std::vector<std::size_t> fenwick(active.size() + 1);
    std::size_t total = 0;
    for (std::size_t r = 1; r <= n; ++r)
    {
        const auto row = rows[r - 1];
        if (row != n)
        {
            ++total;
            active[row / 64] |= std::uint64_t{1} << (row % 64);
            for (auto i = row / 64 + 1; i < fenwick.size(); i += i & (~i + 1))
            {
                ++fenwick[i];
            }
        }
        for (auto id = head[r]; id != q; id = next[id])
        {
            const auto left = ranges[id].first;
            const auto word = left / 64;
            const auto mask = (std::uint64_t{1} << (left % 64)) - 1;
            std::size_t before_left = std::popcount(active[word] & mask);
            for (auto i = word; i != 0; i &= i - 1)
            {
                before_left += fenwick[i];
            }
            result[id] = r - left - (total - before_left);
        }
    }
    return result;
}

class StaticRangeLIS
{
    using Index = std::size_t;

    struct Level
    {
        std::vector<std::uint64_t> words;
        std::vector<Index> prefix;
        Index zeros;

        [[nodiscard]] Index Rank(Index i) const noexcept
        {
            const auto block = i / 64;
            const auto offset = i % 64;
            const auto mask = (std::uint64_t{1} << offset) - 1;
            return prefix[block] + std::popcount(words[block] & mask);
        }
    };

public:
    template <class Sequence>
        requires std::ranges::random_access_range<const Sequence> && std::ranges::sized_range<const Sequence> &&
                 std::integral<std::ranges::range_value_t<const Sequence>>
    explicit StaticRangeLIS(const Sequence &values)
        : size_(static_cast<Index>(std::ranges::size(values)))
    {
        BuildIndex(detail::StaticLisInputDeficits(values));
    }

    std::size_t length(std::size_t left, std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size_)
        {
            throw std::out_of_range("StaticRangeLIS: invalid interval");
        }
#endif
        if (left == right)
        {
            return 0;
        }
        Index result = right - left;
        Index first = positions_.empty() ? 0 : positions_[left];
        Index last = positions_.empty() ? 0 : positions_.back();
        Index bit = levels_.size();
        for (const auto &level : levels_)
        {
            if (first == last)
            {
                break;
            }
            --bit;
            const auto a = level.Rank(first), b = level.Rank(last);
            if (((right >> bit) & 1) != 0)
            {
                result -= (last - first) - (b - a);
                first = level.zeros + a;
                last = level.zeros + b;
            }
            else
            {
                first -= a;
                last -= b;
            }
        }
        return result;
    }

private:
    Index size_;
    std::vector<Level> levels_;
    std::vector<Index> positions_;

    // 列が範囲外を指す行は、どの照会でも数えない。残った行だけを索引に入れる。
    void BuildIndex(std::vector<Index> values)
    {
        positions_.resize(size_ + 1);
        Index write = 0;
        for (Index i = 0; i < size_; ++i)
        {
            if (values[i] < size_)
            {
                values[write++] = values[i];
            }
            positions_[i + 1] = write;
        }
        if (write == 0)
        {
            positions_.clear();
            return;
        }
        values.resize(write);
        std::vector<Index> next(write);
        const auto bits = std::bit_width(size_);
        levels_.reserve(bits);
        for (auto bit = bits; bit != 0;)
        {
            --bit;
            auto &level = levels_.emplace_back();
            const auto word_count = values.size() / 64 + (values.size() % 64 != 0);
            level.words.resize(word_count + 1);
            level.prefix.resize(word_count + 1);
            for (Index i = 0; i < values.size(); ++i)
            {
                level.words[i / 64] |= std::uint64_t((values[i] >> bit) & 1) << (i % 64);
            }
            for (Index i = 0; i < word_count; ++i)
            {
                level.prefix[i + 1] = level.prefix[i] + std::popcount(level.words[i]);
            }
            level.zeros = values.size() - level.prefix.back();
            Index zero = 0, one = level.zeros;
            for (const auto value : values)
            {
                auto &position = ((value >> bit) & 1) != 0 ? one : zero;
                next[position++] = value;
            }
            values.swap(next);
        }
    }
};

#endif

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
    std::size_t n{}, q{};
    verify_in >> n >> q;
    std::vector<std::int64_t> values(n);
    for (auto &value : values)
    {
        verify_in >> value;
    }
    std::vector<sirkit::RectangleLISQuery> ranges(q);
    for (auto &range : ranges)
    {
        verify_in >> range.right >> range.maximum;
    }
    for (const auto length : sirkit::rectangle_lis_lengths(values, ranges))
    {
        verify_out << length << '\n';
    }
}
