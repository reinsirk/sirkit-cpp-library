// Verify: ローカル入力例回帰

// Library: Algorithm/Capped_Range_LIS.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（値による分割と境界をまたぐ区間）: https://hexagonmath.org/pdf/2612.07732v1
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/capped_range_lis.md
//
// API一覧
// CappedRangeLIS<T,Strict=true>(values,limit): 整数列と長さの上限を指定する。limitは正のint。
// Tはboolを除く64ビット以下の整数。Strict=trueなら狭義増加、falseなら非減少。
// length(l,r): 半開区間[l,r)の最長増加部分列の長さと上限の小さい方。O(log²(n+2))時間。
// set(i,x): 位置iの値をxに置き換える。上限をtとして償却O((t+1)log³(n+2))時間。
// size()/empty()/limit()/get(i)/values()/length(): 要素数、空判定、上限、値、列の読み取り専用span、全体の長さ（上限付き）。各O(1)。
// 添字は0始まり。n<=INT_MAX/4。構築・コピーはO(1+n log²(n+2))時間、O(1+n log(n+2))領域。
// コピーは独立。移動元と更新中にメモリ確保に失敗した列は空で上限0。通常の更新後もspanは有効。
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
#include <climits>
#include <iterator>
#include <type_traits>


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

#ifndef SIRKIT_CAPPED_RANGE_LIS_DEFINED
#define SIRKIT_CAPPED_RANGE_LIS_DEFINED

namespace detail
{
inline void CheckCappedLisSize(std::size_t n)
{
    if (n > INT_MAX / 4)
    {
        throw std::length_error("CappedRangeLIS: size");
    }
}

template <class T, bool Strict>
struct CappedLisState
{
    using Vec = std::vector<int>;
    using Pair = std::pair<int, int>;
    // pos が先頭のとき、右端が death に達すると長さへの寄与が消える。
    // match は右端 pos で寄与を失う先頭の位置。なければ 0 とする。
    struct Cell
    {
        int pos, death, match;
    };
    using Cells = std::vector<Cell>;
    // 両向きの区間極値を持つ。位置は1..n、番兵は0とn+1。
    struct Index
    {
        static constexpr int kBlock = 32;
        int hi = 0, lo = INT_MAX;
        Cells cells;
        std::unique_ptr<Index[]> child;
        int count = 0, split = 0;
        void refresh()
        {
            if (child)
            {
                hi = std::max(child[0].hi, child[1].hi);
                lo = std::min(child[0].lo, child[1].lo);
                count = child[0].count + child[1].count;
            }
            else
            {
                hi = 0;
                lo = INT_MAX;
                count = static_cast<int>(cells.size());
                for (auto c : cells)
                {
                    if (c.death > hi)
                    {
                        hi = c.death;
                    }
                    if (c.match < lo)
                    {
                        lo = c.match;
                    }
                }
            }
        }
        void build(std::span<const Cell> a)
        {
            if (a.size() <= kBlock)
            {
                cells.assign(a.begin(), a.end());
            }
            else
            {
                int mid = static_cast<int>(a.size() / 2);
                split = a[mid - 1].pos;
                child = std::make_unique<Index[]>(2);
                child[0].build(a.first(mid));
                child[1].build(a.subspan(mid));
            }
            refresh();
        }
        void list(Cells &res) const
        {
            if (!child)
            {
                res.insert(res.end(), cells.begin(), cells.end());
            }
            else
            {
                child[0].list(res);
                child[1].list(res);
            }
        }
        // edits は位置の昇順。pos == death は削除、負の欄は変更しない。
        void update(std::span<const Cell> edits)
        {
            if (child)
            {
                auto mid = split;
                auto j = std::partition_point(edits.begin(), edits.end(), [&](Cell c)
                                              {
                                                  return c.pos <= mid;
                                              }) -
                         edits.begin();
                if (j)
                {
                    child[0].update(edits.first(j));
                }
                if (j < std::ssize(edits))
                {
                    child[1].update(edits.subspan(j));
                }
                int size = child[0].count + child[1].count;
                if (size <= kBlock || 4 * std::min(child[0].count, child[1].count) < size)
                {
                    Cells sorted;
                    sorted.reserve(size);
                    list(sorted);
                    child.reset();
                    build(sorted);
                    return;
                }
            }
            else
            {
                auto it = cells.begin();
                for (auto [s, d, m] : edits)
                {
                    while (it != cells.end() && it->pos < s)
                    {
                        ++it;
                    }
                    if (it == cells.end() || it->pos != s)
                    {
                        it = cells.insert(it, {s, d, m}) + 1;
                    }
                    else if (s == d)
                    {
                        it = cells.erase(it);
                    }
                    else
                    {
                        if (d >= 0)
                        {
                            it->death = d;
                        }
                        if (m >= 0)
                        {
                            it->match = m;
                        }
                        ++it;
                    }
                }
                if (cells.size() > kBlock)
                {
                    Cells a;
                    a.swap(cells);
                    build(a);
                    return;
                }
            }
            refresh();
        }
        // (s,d) と (r,lambda) を位置の昇順で列挙する。
        template <bool Reverse>
        void cross(int k, std::vector<Pair> &out, int limit = Reverse ? INT_MAX : 0) const
        {
            if (Reverse ? lo > k : hi <= k)
            {
                return;
            }
            if (!child)
            {
                for (auto c : cells)
                {
                    if constexpr (Reverse)
                    {
                        if (c.pos > k && c.match <= k && c.pos <= limit)
                        {
                            out.emplace_back(c.pos, c.match);
                        }
                    }
                    else if (c.pos <= k && c.death > k && c.pos >= limit)
                    {
                        out.emplace_back(c.pos, c.death);
                    }
                }
            }
            else
            {
                int m = split;
                if (Reverse ? k < m : limit <= m)
                {
                    child[0].template cross<Reverse>(k, out, limit);
                }
                if (Reverse ? limit > m : k > m)
                {
                    child[1].template cross<Reverse>(k, out, limit);
                }
            }
        }
    };
    using Key = std::pair<T, int>;
    struct Node
    {
        Index data;
        Key pivot{};
        std::unique_ptr<Node[]> child;
    };
    std::vector<T> values;
    int n, cap, requested;
    Node root;
    Key key(int pos) const
    {
        return {values[pos - 1], Strict ? -pos : pos};
    }
    using Arcs = std::vector<Pair>;
    // 根だけが持つ、任意区間の長さを求めるための索引。
    struct Rank
    {
        // 各ブロックの終端でも残る行の終点だけを昇順に持つ。
        static constexpr int kWidth = 32;
        int base = 1;
        Vec death, unmatched;
        std::vector<Vec> survived;
        void leaf(int j)
        {
            int start = (j - base) * kWidth;
            int end = std::min(start + kWidth, static_cast<int>(death.size()));
            auto &a = survived[j];
            a.clear();
            for (int i = start; i < end; ++i)
            {
                if (death[i] > end)
                {
                    a.push_back(death[i]);
                }
            }
            std::sort(a.begin(), a.end());
        }
        void merge(int j, int size)
        {
            const auto &a = survived[2 * j], &b = survived[2 * j + 1];
            auto &c = survived[j];
            int end = std::min(static_cast<int>(death.size()), (j + 1) * size - base * kWidth);
            c.clear();
            auto l = std::upper_bound(a.begin(), a.end(), end);
            std::merge(l, a.end(), b.begin(), b.end(), std::back_inserter(c));
        }
        void build(std::span<const Cell> c, int cap)
        {
            death.resize(c.size());
            unmatched.clear();
            for (auto [s, d, m] : c)
            {
                death[s - 1] = d;
                if (!m)
                {
                    unmatched.push_back(s);
                }
            }
            base = static_cast<int>(std::bit_ceil((c.size() + kWidth - 1) / kWidth));
            survived.resize(base * 2);
            for (int b = base, size = kWidth; b; b /= 2, size *= 2)
            {
                for (int j = b; j < 2 * b; ++j)
                {
                    survived[j].reserve(std::min(size, cap));
                    if (b == base)
                    {
                        leaf(j);
                    }
                    else
                    {
                        merge(j, size);
                    }
                }
            }
        }
        int length(int a, int b) const
        {
            int result = static_cast<int>(std::upper_bound(unmatched.begin(), unmatched.end(), b) - unmatched.begin());
            int local = 0;
            for (int i = a - a % kWidth; i < a; ++i)
            {
                local += death[i] > b;
            }
            result -= local;
            for (int j = base + a / kWidth; j > 1; j /= 2)
            {
                if (j & 1)
                {
                    const auto &v = survived[j - 1];
                    // 左の完全部分木には少なくとも、その末尾の行が残っている。
                    if (v.back() > b)
                    {
                        result -= static_cast<int>(v.end() - std::upper_bound(v.begin(), v.end(), b));
                    }
                }
            }
            return result;
        }
        void change(int k, int d_k, const Arcs &x, const Arcs &y, const Vec &matches)
        {
            int pos = base + (k - 1) / kWidth;
            // k より左では、残っている全行の末尾だけが置き換わる。
            auto path = [&](int s, auto visit)
            {
                for (int i = base + (s - 1) / kWidth, j = pos; i != j; i /= 2, j /= 2)
                {
                    visit(survived[i]);
                }
            };
            for (auto [s, d] : x)
            {
                path(s, [](auto &v)
                     {
                         v.pop_back();
                     });
                death[s - 1] = static_cast<int>(death.size()) + 1;
            }
            death[k - 1] = d_k;
            while (!unmatched.empty() && unmatched.back() >= k)
            {
                unmatched.pop_back();
            }
            for (int j = 0; j < std::ssize(y); ++j)
            {
                int s = matches[j], r = y[j].first;
                if (!s)
                {
                    unmatched.push_back(r);
                }
                else if (s != k)
                {
                    death[s - 1] = r;
                    path(s, [&](auto &v)
                         {
                             v.push_back(r);
                         });
                }
            }
            for (auto [s, d] : x)
            {
                if (death[s - 1] > static_cast<int>(death.size()))
                {
                    path(s, [&](auto &v)
                         {
                             v.push_back(death[s - 1]);
                         });
                }
            }
            // k を含む区間では、左右の結果をマージする。
            leaf(pos);
            for (int i = pos / 2, size = kWidth * 2; i; i /= 2, size *= 2)
            {
                merge(i, size);
            }
        }
    };
    Rank rank;
    // 右向きではFの交差列を調べ、左向きでは位置を反転してGの交差行を調べる。
    struct Zone
    {
        Arcs events;
        struct Item
        {
            const Index *node;
            int priority;
            bool operator<(const Item &b) const
            {
                return priority < b.priority;
            }
        };
        std::vector<Item> heap;
        template <bool Reverse>
        void build(const Arcs &arcs, const Index &other, int k, int n)
        {
            events.clear();
            heap.clear();
            const int q = static_cast<int>(arcs.size());
            if (!q)
            {
                return;
            }
            auto flip = [n](int x)
            {
                return Reverse ? n + 1 - x : x;
            };
            const auto &last = arcs[Reverse ? 0 : q - 1];
            int end = flip(last.first);
            auto key = [&](const Index &v)
            {
                return Reverse ? flip(v.lo) : v.hi;
            };
            auto value = [&](Cell c)
            {
                return Reverse ? flip(c.match) : c.death;
            };
            auto get = [&](int i)
            {
                auto [r, m] = arcs[Reverse ? q - 1 - i : i];
                return Pair{flip(r), flip(m)};
            };
            int j = 0;
            auto [r, m] = get(0);
            auto push = [&](int d, const Index *v)
            {
                if (d > r)
                {
                    heap.push_back({v, d});
                    std::push_heap(heap.begin(), heap.end());
                }
            };
            // 既に取り出した終点は、それ以前の分割点の増分に対応する。
            // 現在の列を超える未使用の終点があれば、その最大値を次のしきい値とする。
            auto take = [&]
            {
                int d = r;
                if (!heap.empty() && heap.front().priority > r)
                {
                    auto [v, a] = heap.front();
                    d = a;
                    std::pop_heap(heap.begin(), heap.end());
                    heap.pop_back();
                    if (v)
                    {
                        while (v->child)
                        {
                            int side = key(v->child[0]) != a;
                            const auto &sibling = v->child[side ^ 1];
                            push(key(sibling), &sibling);
                            v = &v->child[side];
                        }
                        bool skip = true;
                        for (auto c : v->cells)
                        {
                            int x = value(c);
                            if (skip && x == a)
                            {
                                skip = false;
                            }
                            else
                            {
                                push(x, nullptr);
                            }
                        }
                    }
                }
                events.emplace_back(m, d);
                if (++j < q)
                {
                    auto a = get(j);
                    r = a.first;
                    m = a.second;
                }
                else
                {
                    r = n + 1;
                }
            };
            int begin = Reverse ? n + 1 - k : k + 1;
            // 連続する列の間に完全に収まる部分木は、最大値が必要になるまで展開しない。
            auto sweep = [&](auto &&self, const Index &v, int l, int h) -> void
            {
                if (h < begin || l >= end)
                {
                    return;
                }
                // 直前の部分木でその右端まで列を進めてある。最後の要素の終点は必ずhを超える。
                const auto priority = key(v);
                if (priority <= r)
                {
                    return;
                }
                if (l >= begin && h < r)
                {
                    push(priority, &v);
                    return;
                }
                if (v.child)
                {
                    int m = Reverse ? n - v.split : v.split;
                    self(self, v.child[Reverse], l, m);
                    self(self, v.child[!Reverse], m + 1, h);
                }
                else
                {
                    for (int i = 0; i < v.count; ++i)
                    {
                        auto c = v.cells[Reverse ? v.count - 1 - i : i];
                        int pos = flip(c.pos);
                        if (pos < begin)
                        {
                            continue;
                        }
                        if (pos >= end)
                        {
                            break;
                        }
                        while (r < pos)
                        {
                            take();
                        }
                        push(value(c), nullptr);
                    }
                    while (r <= h)
                    {
                        take();
                    }
                }
            };
            sweep(sweep, other, 1, n);
            while (j < q)
            {
                take();
            }
        }
        // max_j sum_{i<=j} ([D_i<=b]-[lambda_i>a]) を、左上の長方形内の点数に変換する。
        // 小さな順列では、Dを整列する隣接交換をlambdaにもその場で反映する。
        void product()
        {
            if (events.size() <= 128)
            {
                for (int i = 1; i < std::ssize(events); ++i)
                {
                    auto [v, d] = events[i];
                    int j = i;
                    while (j > 0 && events[j - 1].second > d)
                    {
                        auto [w, e] = events[j - 1];
                        events[j--] = {std::min(w, v), e};
                        v = std::max(w, v);
                    }
                    events[j] = {v, d};
                }
                return;
            }
            std::size_t m = events.size();
            std::vector<std::size_t> a(m), b(m), order(m), out(m), tmp(12 * m + 64);
            std::iota(a.begin(), a.end(), 0);
            order = a;
            std::sort(a.begin(), a.end(), [&](int i, int j)
                      {
                          return events[i] < events[j];
                      });
            std::sort(order.begin(), order.end(), [&](int i, int j)
                      {
                          return events[i].second < events[j].second;
                      });
            for (std::size_t i = 0; i < m; ++i)
            {
                b[order[i]] = i;
            }
            detail::StaticLisUnitProduct<std::size_t>(a, b, out, tmp);
            auto src = events;
            for (std::size_t i = 0; i < m; ++i)
            {
                events[out[i]] = {src[a[i]].first, src[order[out[i]]].second};
            }
        }
    };
    // xとyは元の境界をまたぐ行・列。xはk未満、yはkより大きい位置（挿入時にはk自身も含む）。
    struct Boundary
    {
        struct Link
        {
            int other;
            bool left;
        };
        Zone right, left;
        Arcs x, y, yf, xg, yg;
        std::vector<Link> rows, cols;
        Vec columns, matches;
        Cells edits;
        int old_death = 0, old_match = 0;
        static int index(const Arcs &arcs, int s)
        {
            return static_cast<int>(std::partition_point(arcs.begin(), arcs.end(),
                                                         [s](Pair item)
                                                         {
                                                             return item.first < s;
                                                         }) -
                                    arcs.begin());
        }
        void collect(const Node &v, int k, int n, bool was, bool now)
        {
            const int cut = k - 1;
            const auto &f = v.child[0].data, &g = v.child[1].data;
            x.clear();
            y.clear();
            yf.clear();
            xg.clear();
            yg.clear();
            v.data.template cross<false>(cut, x);
            v.data.template cross<true>(k, y);
            old_death = was ? n + 1 : k;
            old_match = was ? 0 : k;
            for (auto [r, s] : y)
            {
                if (s == k)
                {
                    old_death = r;
                }
            }
            for (auto [s, d] : x)
            {
                if (d == k)
                {
                    old_match = s;
                }
            }
            if (now)
            {
                y.insert(y.begin(), {k, old_match});
            }
            // 右端を候補列の末尾までに限れば、それより先の分割点は寄与しない。左側も同様。
            if (!y.empty())
            {
                f.template cross<true>(cut, yf, y.back().first);
            }
            if (!x.empty())
            {
                g.template cross<false>(cut, xg, x.front().first);
            }
            if (now)
            {
                g.template cross<true>(cut, yg, y.back().first);
            }
            right.template build<false>(yf, g, cut, n);
            left.template build<true>(xg, f, cut, n);
            right.product();
            left.product();
        }
        // k-1をまたぐ列は、Gの列と右側のしきい値を合わせた先頭cap個。
        // kをまたぐ列のうち、この列挙から外れるものがあれば、それがkの新しい終点になる。
        int link_columns(int k, int n, int cap, bool now)
        {
            rows.assign(x.size(), {cap, false});
            matches.assign(y.size(), 0);
            cols.clear();
            columns.clear();
            int death = n + 1;
            std::size_t h = 0, p = 0;
            for (int j = 0; j < std::ssize(y); ++j)
            {
                int r = y[j].first;
                bool right_end = h < right.events.size() && right.events[h].second == r;
                bool from_g = now ? (p < yg.size() && yg[p].first == r) : !right_end;
                if (static_cast<int>(cols.size()) == cap || (!from_g && !right_end))
                {
                    death = r;
                    matches[j] = k;
                    continue;
                }
                columns.push_back(j);
                if (from_g)
                {
                    ++p;
                    cols.push_back({0, true});
                }
                else
                {
                    int s = right.events[h++].first;
                    if (s > 0)
                    {
                        // Fの交差行は親の交差行に含まれるか、上限で先頭から落ちている。
                        int i = index(x, s);
                        if (x[i].first == s)
                        {
                            rows[i] = {static_cast<int>(cols.size()), false};
                        }
                    }
                    cols.push_back({s, false});
                }
            }
            // 左の点(p,q)は p>a かつ q>b のとき寄与。終点を持たない点はq=n+1。
            int i = static_cast<int>(x.size());
            for (auto [lambda, t] : left.events)
            {
                int s = n + 1 - t, r = n + 1 - lambda;
                while (i > 0 && x[i - 1].first > s)
                {
                    --i;
                }
                if (!i)
                {
                    break;
                }
                int j = index(y, r);
                int column = cap;
                // Gの交差列でyの末尾以下のものは必ずyにある。
                if (j < std::ssize(y) && r != death)
                {
                    column = j - (r > death);
                    cols[column] = {s, true};
                }
                // sは左側のしきい値なので、xの先頭以降なら一致する行がある。
                rows[i - 1] = {column, true};
            }
            return death;
        }
        void link_rows(int n, int cap)
        {
            // 右側の増分が左側以上になる最初の列は、開始位置を左にずらすと右にしか動かない。
            // deltaは左の増分から右の増分を引いた値。frontierは走査済みの列数。
            int frontier = 0, delta = 0;
            // satは、この行を加える前の長さが初めて上限に達する列。足りない列は末尾に仮置き。
            int sat = cap - 1;
            edits.clear();
            for (int i = static_cast<int>(x.size()) - 1; i >= 0; --i)
            {
                auto [s, old] = x[i];
                auto row = rows[i];
                delta += row.left ? row.other >= frontier : row.other < frontier;
                while (delta > 0 && frontier < std::ssize(cols))
                {
                    auto col = cols[frontier++];
                    delta -= col.left ? col.other >= s : col.other < s;
                }
                int threshold = delta > 0 ? cap : frontier - 1;
                // 左の行は「自分の終点」と「追いつく列」の早い方、Fの行は遅い方で寄与が消える。
                int j = row.left ? std::min(row.other, threshold) : std::max(row.other, threshold);
                j = std::min(j, sat);
                int d = n + 1;
                if (j < std::ssize(columns))
                {
                    int r = columns[j];
                    d = y[r].first;
                    matches[r] = s;
                }
                if (j == sat)
                {
                    --sat;
                    while (sat >= 0 && sat < std::ssize(columns) && matches[columns[sat]])
                    {
                        --sat;
                    }
                }
                if (d != old)
                {
                    edits.push_back({s, d, -1});
                }
            }
            std::reverse(edits.begin(), edits.end());
        }
    };
    Boundary boundary;
    // 子の更新後に親の対応を求め直す。変化がなければ祖先の更新も省ける。
    bool repair(Node &v, int k, bool was, bool now)
    {
        boundary.collect(v, k, n, was, now);
        int d = boundary.link_columns(k, n, cap, now);
        boundary.link_rows(n, cap);
        const auto &matches = boundary.matches;
        const auto &y = boundary.y;
        auto &edits = boundary.edits;
        if (was && !now)
        {
            edits.push_back({k, k, k});
        }
        else if (now && (!was || d != boundary.old_death || boundary.old_match != matches[0]))
        {
            edits.push_back({k, d, matches[0]});
        }
        for (int j = static_cast<int>(now); j < std::ssize(y); ++j)
        {
            if (matches[j] != y[j].second)
            {
                edits.push_back({y[j].first, -1, matches[j]});
            }
        }
        if (edits.empty())
        {
            return false;
        }
        v.data.update(edits);
        if (&v == &root)
        {
            rank.change(k, d, boundary.x, y, matches);
        }
        return true;
    }
    static constexpr int kBucket = 32;
    using RankType = std::uint32_t;
    using Perm = std::span<RankType>;
    using ConstPerm = std::span<const RankType>;
    // 親の構築には上限を適用する前の両子の終点を使う。値の順位は最初の1回だけ求める。
    // 構築中だけ共有する作業領域。
    struct Builder
    {
        Vec index, previous;
        Cells list;
        std::unique_ptr<RankType[]> work;
        bool vectorized = false;
    };
    void build(Node &v, std::span<const int> p, ConstPerm perm, Perm raw, Builder &tmp)
    {
        const int m = static_cast<int>(p.size());
        const bool small = p.size() <= (tmp.vectorized ? detail::kLisVectorLeaf : detail::kLisScalarLeaf);
        if (m > kBucket)
        {
            int mid = m / 2;
            v.pivot = key(p[mid]);
            v.child = std::make_unique<Node[]>(2);
            std::vector<RankType> group(m), part(m), where(small ? 0 : m);
            int left = 0, right = mid;
            for (int i = 0; i < m; ++i)
            {
                bool high = perm[i] >= static_cast<unsigned>(mid);
                int j = high ? right++ : left++;
                group[j] = perm[i] - high * mid;
                if (!small)
                {
                    where[j] = i;
                }
            }
            build(v.child[0], p.first(mid), ConstPerm(group).first(mid), Perm(part).first(mid), tmp);
            build(v.child[1], p.subspan(mid), ConstPerm(group).subspan(mid), Perm(part).subspan(mid), tmp);
            if (!small)
            {
                std::vector<RankType> high(m);
                std::iota(group.begin(), group.end(), 0);
                std::iota(high.begin(), high.end(), 0);
                for (int i = 0; i < mid; ++i)
                {
                    group[where[i]] = part[i] == static_cast<unsigned>(mid) ? m : where[part[i]];
                }
                for (int i = mid; i < m; ++i)
                {
                    high[where[i]] = part[i] == static_cast<unsigned>(m - mid) ? m : where[mid + part[i]];
                }
                detail::StaticLisPartialProduct<RankType>(group, high, raw, {tmp.work.get(), std::size_t(m) * 34});
            }
        }
        if (small)
        {
            detail::StaticLisLeafDeficits(perm, raw, tmp.vectorized);
        }
        auto &c = tmp.list;
        c.resize(m);
        auto &next = tmp.index;
        auto &prev = tmp.previous;
        for (int i = 0; i < m; ++i)
        {
            c[i] = {p[perm[i]], n + 1, 0};
        }
        for (int i = 0; i < m; ++i)
        {
            if (raw[i] < p.size())
            {
                c[raw[i]].match = i + 1;
            }
        }
        // 生き残っている開始位置のうち、右端に近いcap個だけを連結リストに残す。
        int first = 0, active = 0;
        for (int i = 0; i < m; ++i)
        {
            int j = c[i].match - 1;
            c[i].match = 0;
            next[i] = i + 1;
            prev[i] = i - 1;
            ++active;
            if (j < 0 || c[j].death != n + 1)
            {
                if (active <= cap)
                {
                    continue;
                }
                j = first;
            }
            --active;
            c[j].death = c[i].pos;
            c[i].match = c[j].pos;
            if (first == j)
            {
                first = next[j];
            }
            else
            {
                next[prev[j]] = next[j];
            }
            prev[next[j]] = prev[j];
        }
        v.data.build(c);
        if (&v == &root)
        {
            rank.build(c, cap);
        }
    }
    void build(Node &v, Vec p)
    {
        Builder tmp;
        int m = static_cast<int>(p.size());
        tmp.index.resize(m);
        tmp.previous.resize(m);
        std::iota(tmp.index.begin(), tmp.index.end(), 0);
        std::sort(tmp.index.begin(), tmp.index.end(), [&](int i, int j)
                  {
                      return key(p[i]) < key(p[j]);
                  });
        std::vector<RankType> perm(m), raw(m);
        Vec order(m);
        for (int i = 0; i < m; ++i)
        {
            perm[tmp.index[i]] = i;
            order[i] = p[tmp.index[i]];
        }
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
        tmp.vectorized = __builtin_cpu_supports("avx2") != 0;
#endif
        if (p.size() > (tmp.vectorized ? detail::kLisVectorLeaf : detail::kLisScalarLeaf))
        {
            tmp.work = std::make_unique_for_overwrite<RankType[]>(detail::StaticLisWorkspaceSize(m));
        }
        build(v, order, perm, raw, tmp);
    }
    // 子の大きさが全体の1/4を割ったら、その部分木だけを再構築する。
    bool change(Node &v, int k, T before, T after, bool was, bool now)
    {
        if (v.child)
        {
            int i = Key{before, Strict ? -k : k} >= v.pivot;
            int j = Key{after, Strict ? -k : k} >= v.pivot;
            bool changed = false;
            if (was && now && i == j)
            {
                changed = change(v.child[i], k, before, after, true, true);
            }
            else
            {
                if (was)
                {
                    changed = change(v.child[i], k, before, after, true, false);
                }
                if (now)
                {
                    changed |= change(v.child[j], k, before, after, false, true);
                }
            }
            if (!changed)
            {
                return false;
            }
            const int m = v.data.count + now - was;
            if (m > kBucket / 2 && 4 * std::min(v.child[0].data.count, v.child[1].data.count) >= m)
            {
                return repair(v, k, was, now);
            }
        }
        Cells a;
        v.data.list(a);
        Vec p;
        for (auto c : a)
        {
            if (c.pos != k)
            {
                p.push_back(c.pos);
            }
        }
        if (now)
        {
            p.insert(std::lower_bound(p.begin(), p.end(), k), k);
        }
        v = Node{};
        build(v, std::move(p));
        return true;
    }
    explicit CappedLisState(std::span<const T> input, int limit)
        : values(input.begin(), input.end()), n(static_cast<int>(input.size())), cap(std::min(n, limit)), requested(limit)
    {
        Vec p(n);
        std::iota(p.begin(), p.end(), 1);
        build(root, std::move(p));
    }
};
} // namespace detail

template <std::integral T, bool Strict = true>
    requires(!std::same_as<T, bool> && std::same_as<T, std::remove_cv_t<T>> && sizeof(T) <= 8)
class CappedRangeLIS
{
    using State = detail::CappedLisState<T, Strict>;
    std::unique_ptr<State> state_;
#ifndef SKIP_RUNTIME_CHECKS
    void check_index(int i) const
    {
        if (i < 0 || i >= size())
        {
            throw std::out_of_range("CappedRangeLIS: index");
        }
    }
#endif
public:
    explicit CappedRangeLIS(std::span<const T> values, int limit)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (limit < 1)
        {
            throw std::invalid_argument("CappedRangeLIS: limit");
        }
#endif
        detail::CheckCappedLisSize(values.size());
        state_ = std::make_unique<State>(values, limit);
    }
    CappedRangeLIS(const CappedRangeLIS &other)
    {
        if (other.state_)
        {
            state_ = std::make_unique<State>(other.values(), other.limit());
        }
    }
    CappedRangeLIS &operator=(const CappedRangeLIS &other)
    {
        if (this != &other)
        {
            *this = CappedRangeLIS(other);
        }
        return *this;
    }
    CappedRangeLIS(CappedRangeLIS &&) noexcept = default;
    CappedRangeLIS &operator=(CappedRangeLIS &&) noexcept = default;

    [[nodiscard]] int size() const noexcept
    {
        return state_ ? state_->n : 0;
    }
    [[nodiscard]] bool empty() const noexcept
    {
        return size() == 0;
    }
    [[nodiscard]] int limit() const noexcept
    {
        return state_ ? state_->requested : 0;
    }
    [[nodiscard]] std::span<const T> values() const noexcept
    {
        return state_ ? std::span<const T>(state_->values) : std::span<const T>{};
    }
    [[nodiscard]] T get(int i) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        check_index(i);
#endif
        return state_->values[i];
    }
    void set(int i, T value)
    {
#ifndef SKIP_RUNTIME_CHECKS
        check_index(i);
#endif
        if (value == state_->values[i])
        {
            return;
        }
        const auto old = std::exchange(state_->values[i], value);
        try
        {
            state_->change(state_->root, i + 1, old, value, true, true);
        }
        catch (...)
        {
            state_.reset();
            throw;
        }
    }
    [[nodiscard]] int length() const noexcept
    {
        return state_ ? static_cast<int>(state_->rank.unmatched.size()) : 0;
    }
    [[nodiscard]] int length(int left, int right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left < 0 || left > right || right > size())
        {
            throw std::out_of_range("CappedRangeLIS: range");
        }
#endif
        return left < right ? state_->rank.length(left, right) : 0;
    }
};
template <class T>
CappedRangeLIS(const std::vector<T> &, int) -> CappedRangeLIS<T>;
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
#include <cstdint>
#include <iostream>
#include <vector>

int main()
{
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    int n, q, limit;
    std::cin >> n >> q >> limit;
    std::vector<std::int64_t> values(n);
    for (auto &x : values)
    {
        std::cin >> x;
    }
    sirkit::CappedRangeLIS lis(values, limit);
    for (int i = 0; i < q; ++i)
    {
        int type, left;
        std::cin >> type >> left;
        if (type == 0)
        {
            std::int64_t value;
            std::cin >> value;
            lis.set(left, value);
        }
        else
        {
            int right;
            std::cin >> right;
            std::cout << lis.length(left, right) << '\n';
        }
    }
}
