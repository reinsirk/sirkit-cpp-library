// Verify: ローカル入力例回帰

// Library: Algorithm/Dynamic_LIS.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（ブロック間での末尾の伝播）: https://github.com/iwiwi/algorithm-proofs/tree/main/08-Fully-dynamic-longest-increasing-subsequences-with-near-square-root-update-time
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dynamic_lis.md
//
// API一覧
// DynamicLIS<T>(capacity): 長さの上限を決めて空の列を作る。Tはboolを除く64ビット以下の整数。
// DynamicLIS<T>(values,capacity): spanまたはvectorの初期列を使う。上限を省くと初期長。
// size()/empty()/capacity()/length(): 現在の長さ、空判定、上限、狭義LISの長さ。各O(1)。
// insert(i,x)/erase(i)/set(i,x): 0始まりでiの直前へ挿入・iを削除・iを置換。末尾への挿入も可。
// get(i)/values(): 位置iの値、列全体のコピー。上限をCとしてO(√(C+1))、O(size()+√(C+1))時間。
// CはINT_MAX/4以下。構築・領域はO((C+1)log²(C+2))以内、各編集は最悪O(√(C+1)log²(C+2))時間。
// コピーは独立、移動元は上限0の空列。編集途中でメモリ確保に失敗した場合も上限0の空列。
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
#include <iterator>
#include <optional>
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

#ifndef SIRKIT_DYNAMIC_LIS_DEFINED
#define SIRKIT_DYNAMIC_LIS_DEFINED

namespace detail
{
template <class Key>
struct DynamicLisState
{
    using Id = std::uint32_t;
    using Maybe = std::optional<Key>;

    // 境界ごとの最小末尾の集合。異なる最上位ビットだけで分岐するので深さは高々64。
    // 確定した根は変更せず、同一ブロックの走査中に作った節点だけ上書きする。
    struct Frontiers
    {
        struct Cell
        {
            Key low, high;
            Id left, right;
            int count;
        };
        static constexpr Id kArea = Id{1} << 31;
        std::array<std::vector<std::unique_ptr<Cell[]>>, 2> pages;
        unsigned shift;
        Id mask;
        Id next = 0;
        Id first = 1;

        explicit Frontiers(std::size_t width)
            : shift(unsigned(std::bit_width(width)) + 2), mask((Id{1} << shift) - 1)
        {
            push({});
        }
        Cell &cell(Id id) const
        {
            return pages[id >> 31][(id & (kArea - 1)) >> shift][id & mask];
        }
        Id push(Cell item)
        {
            const Id pos = next & (kArea - 1);
            if (pos == kArea - 1)
            {
                throw std::length_error("DynamicLIS: too many frontier nodes");
            }
            auto &area = pages[next >> 31];
            if ((pos >> shift) == area.size())
            {
                area.push_back(std::make_unique_for_overwrite<Cell[]>(mask + 1));
            }
            cell(next) = item;
            return next++;
        }
        void switch_area()
        {
            next = ((next & kArea) ^ kArea) | Id{1};
            first = next;
        }
        void freeze()
        {
            first = next;
        }
        int size(Id t) const
        {
            return cell(t).count;
        }

        void append(Id t, std::vector<Key> &dest) const
        {
            if (!t)
            {
                return;
            }
            const auto &v = cell(t);
            if (!v.left)
            {
                dest.push_back(v.low);
                return;
            }
            append(v.left, dest);
            append(v.right, dest);
        }
        Id clone(Id t)
        {
            if (!t)
            {
                return 0;
            }
            auto v = cell(t);
            if (v.left)
            {
                v.left = clone(v.left);
                v.right = clone(v.right);
            }
            return push(v);
        }
        Id parent(Id old, Id l, Id r)
        {
            if (!l)
            {
                return r;
            }
            if (!r)
            {
                return l;
            }
            Cell node{cell(l).low, cell(r).high, l, r, size(l) + size(r)};
            if (old >= first && old < next)
            {
                cell(old) = node;
                return old;
            }
            return push(node);
        }
        static std::uint64_t ordered(Key x)
        {
            return static_cast<std::uint64_t>(x) -
                   static_cast<std::uint64_t>(std::numeric_limits<Key>::min());
        }
        Id add(Id t, Key x)
        {
            if (!t)
            {
                return push({x, x, 0, 0, 1});
            }
            auto v = cell(t);
            const auto bit = std::bit_floor(ordered(v.low) ^ ordered(v.high));
            if (!bit || (ordered(v.low) ^ ordered(x)) > ((bit - 1) | bit))
            {
                const auto leaf = push({x, x, 0, 0, 1});
                return x < v.low ? parent(0, leaf, t) : parent(0, t, leaf);
            }
            if ((ordered(x) & bit) != 0)
            {
                return parent(t, v.left, add(v.right, x));
            }
            return parent(t, add(v.left, x), v.right);
        }
        Id drop(Id t, Key x)
        {
            auto v = cell(t);
            if (!v.left)
            {
                return 0;
            }
            if (x <= cell(v.left).high)
            {
                return parent(t, drop(v.left, x), v.right);
            }
            return parent(t, v.left, drop(v.right, x));
        }
        Id toggle(Id t, Key x, int sign)
        {
            return sign > 0 ? add(t, x) : drop(t, x);
        }
        int below(Id t, Key x) const
        {
            int n = 0;
            for (;;)
            {
                const auto &v = cell(t);
                if (v.high < x)
                {
                    return n + v.count;
                }
                if (x <= v.low)
                {
                    return n;
                }
                if (x <= cell(v.left).high)
                {
                    t = v.left;
                }
                else
                {
                    n += size(v.left);
                    t = v.right;
                }
            }
        }
        Maybe successor(Id t, Key x) const
        {
            if (!t || cell(t).high < x)
            {
                return std::nullopt;
            }
            while (cell(t).low < x)
            {
                auto &v = cell(t);
                t = x <= cell(v.left).high ? v.left : v.right;
            }
            return cell(t).low;
        }
        Key select(Id t, int rank) const
        {
            while (cell(t).left)
            {
                auto &v = cell(t);
                int w = size(v.left);
                if (rank <= w)
                {
                    t = v.left;
                }
                else
                {
                    rank -= w;
                    t = v.right;
                }
            }
            return cell(t).low;
        }
        Id step(Id t, Key x, Maybe old)
        {
            if (old == x)
            {
                return t;
            }
            if (old)
            {
                t = drop(t, *old);
            }
            return add(t, x);
        }
        // 昇順の末尾から圧縮二分木を組み立てる。等しい値は葉1個にまとめる。
        Id sorted(std::span<const Key> a)
        {
            const auto bit = std::bit_floor(ordered(a.front()) ^ ordered(a.back()));
            if (!bit)
            {
                return push({a.front(), a.front(), 0, 0, 1});
            }
            auto it = std::partition_point(a.begin(), a.end(),
                                           [&](Key k)
                                           {
                                               return (ordered(k) & bit) == 0;
                                           });
            auto n = std::size_t(it - a.begin());
            auto l = sorted(a.first(n));
            return parent(0, l, sorted(a.subspan(n)));
        }
        // 左の最大値が右の最小値未満。境界を含む経路だけをつなぎ直す。
        Id join(Id l, Id r)
        {
            const auto a = cell(l), b = cell(r);
            auto bit = std::bit_floor(ordered(a.low) ^ ordered(b.high));
            if ((ordered(a.high) & bit) != 0)
            {
                return parent(l, a.left, join(a.right, r));
            }
            if ((ordered(b.low) & bit) == 0)
            {
                return parent(r, join(l, b.left), b.right);
            }
            return parent(0, l, r);
        }
        std::vector<Key> tmp;
        static void scan(std::vector<Key> &tops, std::span<const Key> a)
        {
            for (Key x : a)
            {
                auto p = std::lower_bound(tops.begin(), tops.end(), x);
                if (p == tops.end())
                {
                    tops.push_back(x);
                }
                else
                {
                    *p = x;
                }
            }
        }
        Id replay(Id t, std::span<const Key> input)
        {
            freeze();
            if (input.empty())
            {
                return t;
            }
            if ((!t || cell(t).high < input.front()) && std::is_sorted(input.begin(), input.end()))
            {
                auto r = sorted(input);
                return t ? join(t, r) : r;
            }
            if (std::size_t(size(t)) <= 3 * input.size())
            {
                tmp.clear();
                append(t, tmp);
                scan(tmp, input);
                return sorted(tmp);
            }
            for (Key x : input)
            {
                t = step(t, x, successor(t, x));
            }
            return t;
        }
    };

    // 偶数列2iは入力の区間 [k[i-1],k[i])、奇数列2i+1はブロックの値k[i]。
    // 末尾の集合の個数を、これらの列に沿った累積和で表す。
    struct Block
    {
        struct Jump
        {
            int column, weight;
        };
        struct Split
        {
            int lead, offset, width;
        };
        std::vector<Split> splits;
        std::vector<int> columns, tree, kept;
        std::vector<Key> keys, items;
        int distinct = 0;
        Id output = 0, isolated = 0;

        // 左側の先行量と、それを右側が埋める列だけ残す。連結後に親へ渡すのは
        // 各行群の最大値から先頭行のLIS長を引いた関数の差分。注目する列は重複しない。
        int assemble(int id, int l, int r, std::span<const int> ends, std::span<const int> ranks, Jump *&next,
                     Jump *scratch)
        {
            if (l + 1 == r)
            {
                int count = ranks[l + 1] - ranks[l];
                *next++ = {2 * l, count};
                if (ends[l] >= 0)
                {
                    *next++ = {ends[l], 0};
                }
                return count;
            }
            const int p = (l + r) / 2, cut = 2 * p;
            auto a = next;
            const int ca = assemble(id + 1, l, p, ends, ranks, next, scratch);
            auto b = next;
            const int cb = assemble(id + p - l, p, r, ends, ranks, next, scratch);
            int lead = p - l - ca;
            while (a != b && a->column < cut)
            {
                lead += a->weight - (a->column & 1);
                ++a;
            }
            int n = int(next - a), base = int(columns.size());
            splits[id] = {lead, base, n};
            auto x = a, y = b;
            for (int j = 0; j < n; ++j)
            {
                bool left = y == next || (x != b && x->column < y->column);
                auto [col, w] = left ? *x++ : *y++;
                const int gain = left ? 1 - w : w;
                int tied = std::min(gain, lead);
                lead -= tied;
                scratch[j] = {col, (left ? w : 0) + gain - tied};
                columns.push_back(col);
                tree.push_back(gain);
            }
            // 各分岐の差分をFenwick木にして、先行量を埋める最初の列を引けるようにする。
            for (int j = 0; j < n; ++j)
            {
                int k = j | (j + 1);
                if (k < n)
                {
                    tree[base + k] += tree[base + j];
                }
            }
            std::copy_n(scratch, n, a);
            return ca + cb;
        }

        void build(const Frontiers &sets, Id input)
        {
            isolated = 0;
            std::size_t n = items.size();
            keys.clear();
            columns.clear();
            tree.clear();
            if (!n)
            {
                distinct = 0;
                return;
            }
            std::vector<int> ends;
            if (std::is_sorted(items.begin(), items.end()) || std::is_sorted(items.rbegin(), items.rend()))
            {
                const bool reversed = items.front() > items.back();
                if (reversed)
                {
                    std::unique_copy(items.rbegin(), items.rend(), std::back_inserter(keys));
                }
                else
                {
                    std::unique_copy(items.begin(), items.end(), std::back_inserter(keys));
                }
                distinct = int(keys.size());
                ends.assign(distinct + 1, -1);
                if (reversed)
                {
                    for (int j = 1; j < distinct; ++j)
                    {
                        ends[j - 1] = 2 * j + 1;
                    }
                }
            }
            else
            {
                std::vector<std::size_t> perm(n);
                for (std::size_t i = 0; i < n; ++i)
                {
                    perm[i] = i;
                }
                // 同値は位置の降順。位置が増える部分列には同値が2つ入らない。
                std::sort(perm.begin(), perm.end(),
                          [&](auto i, auto j)
                          {
                              return items[i] == items[j] ? i > j : items[i] < items[j];
                          });
                std::vector<int> group(n);
                for (std::size_t i = 0; i < n; ++i)
                {
                    if (i == 0 || keys.back() != items[perm[i]])
                    {
                        keys.push_back(items[perm[i]]);
                    }
                    group[i] = int(keys.size()) - 1;
                }
                distinct = int(keys.size());
                // 最小値k[i]を消す前後のLIS長の差が、初めて0になる列を記録する。
                const auto points = StaticLisDeficits(perm);
                ends.assign(distinct + 1, -1);
                for (std::size_t i = 0; i < n; ++i)
                {
                    if (points[i] < n && group[i] != group[points[i]])
                    {
                        ends[group[i]] = 2 * group[points[i]] + 1;
                    }
                }
            }
            std::vector<int> ranks(distinct + 2);
            if (input && sets.cell(input).high < keys.front())
            {
                std::fill(ranks.begin() + 1, ranks.end(), sets.size(input));
            }
            else if (std::size_t(sets.size(input)) <= 3 * keys.size())
            {
                std::vector<Key> sorted;
                sorted.reserve(sets.size(input));
                sets.append(input, sorted);
                int k = 0;
                for (int j = 0; j < distinct; ++j)
                {
                    while (k < int(sorted.size()) && sorted[k] < keys[j])
                    {
                        ++k;
                    }
                    ranks[j + 1] = k;
                }
            }
            else
            {
                for (int j = 0; j < distinct; ++j)
                {
                    ranks[j + 1] = sets.below(input, keys[j]);
                }
            }
            ranks[distinct + 1] = sets.size(input);
            splits.resize(distinct);
            auto cap = std::size_t(distinct + 1) * std::bit_width(unsigned(distinct)) * 2;
            columns.reserve(cap);
            tree.reserve(cap);
            auto len = 2 * distinct + 1;
            auto mem = std::make_unique_for_overwrite<Jump[]>(2 * len);
            auto next = mem.get();
            assemble(0, 0, distinct + 1, ends, ranks, next, mem.get() + len);
            kept.resize(distinct + 1);
            for (auto it = mem.get(); it < next; ++it)
            {
                if ((it->column & 1) == 0)
                {
                    kept[it->column / 2] = it->weight;
                }
            }
        }
        static constexpr int kLost = std::numeric_limits<int>::max();
        // 追加なら右が同点に追いつく列、削除なら右が厳密に勝つ列を探す。
        int crossing(Split split, int sign) const
        {
            // 左の最終行は、自分の値を1つ選べる。右の開始直前では必ず1以上先行する。
            int need = split.lead + (sign < 0);
            int count = 0;
            auto data = tree.data() + split.offset;
            for (int j = int(std::bit_floor(unsigned(split.width))); j; j >>= 1)
            {
                if (count + j <= split.width && data[count + j - 1] < need)
                {
                    need -= data[count + j - 1];
                    count += j;
                }
            }
            return count == split.width ? kLost : columns[split.offset + count];
        }
        // 1要素の差を子から親へ送る。出力の個数差は返した列から末尾までsign。
        int adjust(int id, int l, int r, int gap, int sign)
        {
            if (l + 1 == r)
            {
                return 2 * gap;
            }
            int p = (l + r) / 2;
            bool left = gap < p;
            int e = left ? adjust(id + 1, l, p, gap, sign) : adjust(id + p - l, p, r, gap, sign);
            if (e < 2 * p || (!left && e == kLost))
            {
                return e;
            }
            auto &split = splits[id];
            const int t = crossing(split, sign);
            if (left)
            {
                split.lead -= sign;
            }
            if (e != kLost)
            {
                const auto pos = columns.data() + split.offset;
                int k = int(std::lower_bound(pos, pos + split.width, e) - pos);
                for (; k < split.width; k |= k + 1)
                {
                    tree[split.offset + k] += left ? -sign : sign;
                }
            }
            return left ? std::min(e, t) : std::max(e, t);
        }
        Maybe pass(Frontiers &sets, Id input, Key x, int sign)
        {
            if (!distinct)
            {
                output = input;
                return x;
            }
            if (isolated && x < keys.front() && (!input || sets.cell(input).high < keys.front()))
            {
                sets.freeze();
                output = input ? sets.join(input, isolated) : isolated;
                return x;
            }
            Key out = x;
            if (x >= keys.front())
            {
                int gap = int(std::upper_bound(keys.begin(), keys.end(), x) - keys.begin());
                int col = adjust(0, 0, distinct + 1, gap, sign);
                if (col == kLost)
                {
                    return std::nullopt;
                }
                int j = col / 2;
                if (col & 1)
                {
                    out = keys[j];
                }
                else
                {
                    // ブロック内の値に挟まれた区間では入力の大きい側が残る。
                    int &count = kept[j];
                    const Id more = sign > 0 ? input : output;
                    int end = j == distinct ? sets.size(more) : sets.below(more, keys[j]);
                    out = std::max(x, sets.select(more, end - count + (sign < 0)));
                    count += sign;
                }
            }
            sets.freeze();
            output = sets.toggle(output, out, sign);
            return out;
        }
    };

    std::size_t limit, width, count;
    Frontiers sets;
    std::vector<Block> blocks;
    std::vector<Key> before, after;
    std::size_t fresh = 0;

    DynamicLisState(std::span<const Key> initial, std::size_t cap)
        : limit(cap), width(std::max<std::size_t>(16, std::size_t{1} << ((std::bit_width(cap) + 1) / 2))),
          count(initial.size()), sets(width)
    {
        do
        {
            auto part = initial.first(std::min(width, initial.size()));
            blocks.emplace_back();
            blocks.back().items.assign(part.begin(), part.end());
            initialize(blocks.size() - 1);
            initial = initial.subspan(part.size());
        } while (!initial.empty());
    }
    Id input(std::size_t i) const
    {
        return i ? blocks[i - 1].output : 0;
    }
    // 入る末尾が全てブロックの値より小さいときは、ブロックだけの木をそのまま共有できる。
    void reset_output(std::size_t i, bool can_clone)
    {
        auto &block = blocks[i];
        block.isolated = 0;
        auto t = input(i);
        if (can_clone && std::size_t(sets.size(block.output)) <= width * 2)
        {
            block.output = sets.clone(block.output);
        }
        else if (t && block.distinct && sets.cell(t).high < block.keys.front())
        {
            block.isolated = sets.replay(0, block.items);
            sets.freeze();
            block.output = sets.join(t, block.isolated);
        }
        else
        {
            block.output = sets.replay(t, block.items);
        }
    }
    void initialize(std::size_t i)
    {
        auto &block = blocks[i];
        if (i)
        {
            block.build(sets, input(i));
        }
        reset_output(i, false);
    }
    // 1回の編集につき、古い領域を参照し得る先頭のブロックを少なくとも1つ更新する。
    // 小さいものを合わせ、大きいものは均等に切る。区切りが同じなら分岐表を再利用する。
    void refresh()
    {
        if (fresh == 0)
        {
            sets.switch_area();
        }
        std::size_t last = fresh + 1, n = blocks[fresh].items.size();
        while (n < width / 2 && last < blocks.size())
        {
            n += blocks[last].items.size();
            ++last;
        }
        if (last == fresh + 1 && n <= width * 2)
        {
            reset_output(fresh, true);
            ++fresh;
        }
        else
        {
            std::vector<Key> a;
            a.reserve(n);
            for (auto i = fresh; i < last; ++i)
            {
                a.insert(a.end(), blocks[i].items.begin(), blocks[i].items.end());
            }
            auto parts = std::max<std::size_t>(1, (n + 2 * width - 1) / (2 * width));
            std::vector<Block> batch(parts);
            std::size_t start = 0;
            for (std::size_t i = 0; i < parts; ++i)
            {
                std::size_t end = start + (n - start) / (parts - i);
                batch[i].items.assign(a.begin() + start, a.begin() + end);
                start = end;
            }
            blocks.erase(blocks.begin() + fresh, blocks.begin() + last);
            blocks.insert(blocks.begin() + fresh, std::make_move_iterator(batch.begin()),
                          std::make_move_iterator(batch.end()));
            for (std::size_t i = 0; i < parts; ++i)
            {
                initialize(fresh);
                ++fresh;
            }
        }
        if (fresh == blocks.size())
        {
            fresh = 0;
        }
    }

    // 長い末尾集合は丸ごと取り出さず、1文字の有無による差だけを共通の接尾辞で追う。
    // 元の後続aを除いた集合が共通部分。余分な末尾が先に置換されると、共通部分の後続が余る。
    std::pair<Maybe, Maybe> difference(Id root, Key x, std::span<const Key> suffix)
    {
        Maybe a = sets.successor(root, x), b = x;
        if (a == b)
        {
            return {};
        }
        // 接尾辞の値が全て余った末尾より大きいなら、その末尾は置き換わらない。
        if (std::all_of(suffix.begin(), suffix.end(),
                        [&](Key y)
                        {
                            return y > a.value_or(x);
                        }))
        {
            return {a, b};
        }
        const auto saved = sets.next;
        sets.freeze();
        if (a)
        {
            root = sets.drop(root, *a);
        }
        for (Key y : suffix)
        {
            Maybe z = sets.successor(root, y);
            if (a && *a >= y && (!z || *a < *z))
            {
                a = z;
            }
            // ループの先頭では b < a（なしは無限大）。b が z に移るとき、
            // a も z に移るか、既に z より大きい。b が消えた場合は必ず両者が一致する。
            if (*b >= y && (!z || *b < *z))
            {
                b = z;
            }
            if (a == b)
            {
                break;
            }
            root = sets.step(root, y, z);
        }
        sets.next = saved;
        return {a, b};
    }
    void propagate(std::size_t i, Maybe x, int sign)
    {
        if (!x)
        {
            return;
        }
        sets.freeze();
        auto &block = blocks[i];
        block.output = sets.toggle(block.output, *x, sign);
        while (++i < blocks.size())
        {
            x = blocks[i].pass(sets, input(i), *x, sign);
            if (!x)
            {
                return;
            }
        }
    }
    // 末尾の数がブロック幅と同程度なら、配列で走査して前後の差を取る。
    void rescan(std::size_t i)
    {
        auto &block = blocks[i];
        before.clear();
        after.clear();
        sets.append(block.output, before);
        sets.append(input(i), after);
        Frontiers::scan(after, block.items);
        // 新しい末尾が古い末尾より先に現れても、各集合は常に相異なる。
        auto old = before.begin(), cur = after.begin();
        while (old != before.end() || cur != after.end())
        {
            if (cur == after.end() || (old != before.end() && *old < *cur))
            {
                propagate(i, *old++, -1);
            }
            else if (old == before.end() || *cur < *old)
            {
                propagate(i, *cur++, 1);
            }
            else
            {
                ++old;
                ++cur;
            }
        }
    }
    std::size_t locate(std::size_t &pos, bool insert) const
    {
        std::size_t i = 0;
        for (;;)
        {
            auto n = blocks[i].items.size();
            if (pos < n || (insert && pos == n))
            {
                return i;
            }
            pos -= n;
            ++i;
        }
    }
    void edit(std::size_t pos, bool remove, Maybe next)
    {
        std::size_t i = locate(pos, !remove);
        auto &block = blocks[i];
        auto &a = block.items;
        if (remove && next == a[pos])
        {
            return;
        }
        bool short_input = std::size_t(sets.size(input(i))) <= 3 * width;
        std::pair<Maybe, Maybe> old, cur;
        if (!short_input)
        {
            auto saved = sets.next;
            auto word = std::span<const Key>(a);
            Id root = sets.replay(input(i), word.first(pos));
            auto suffix = word.subspan(pos + remove);
            if (remove)
            {
                old = difference(root, a[pos], suffix);
            }
            if (next)
            {
                cur = difference(root, *next, suffix);
            }
            sets.next = saved;
        }
        if (remove && next)
        {
            a[pos] = *next;
        }
        else if (remove)
        {
            a.erase(a.begin() + pos);
            --count;
        }
        else
        {
            a.insert(a.begin() + pos, *next);
            ++count;
        }
        if (i)
        {
            block.build(sets, input(i));
        }

        if (short_input)
        {
            rescan(i);
        }
        else if (old.first == cur.first)
        {
            if (old.second != cur.second)
            {
                propagate(i, old.second, -1);
                propagate(i, cur.second, 1);
            }
        }
        else
        {
            // いったん編集位置の文字がない状態を経由して、1要素の差を高々4回送る。
            if (old.first != old.second)
            {
                propagate(i, old.second, -1);
                propagate(i, old.first, 1);
            }
            if (cur.first != cur.second)
            {
                propagate(i, cur.first, -1);
                propagate(i, cur.second, 1);
            }
        }
        refresh();
    }
};
} // namespace detail

template <std::integral T = std::int64_t>
    requires(std::same_as<T, std::remove_cv_t<T>> && !std::same_as<T, bool> &&
             sizeof(T) <= sizeof(std::uint64_t))
class DynamicLIS
{
    using State = detail::DynamicLisState<T>;
    std::unique_ptr<State> state_;
    void edit(std::size_t i, bool remove, std::optional<T> x)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i > size() || (remove && i == size()))
        {
            throw std::out_of_range("DynamicLIS: edit position");
        }
#endif
        if (!remove && size() == capacity())
        {
            throw std::length_error("DynamicLIS: full");
        }
        // 入力検査後にだけ状態を預ける。途中で領域確保に失敗したときは更新途中の根を残さない。
        auto current = std::move(state_);
        current->edit(i, remove, x);
        state_ = std::move(current);
    }

public:
    explicit DynamicLIS(std::size_t capacity) : DynamicLIS({}, capacity)
    {
    }
    explicit DynamicLIS(std::span<const T> initial) : DynamicLIS(initial, initial.size())
    {
    }
    DynamicLIS(std::span<const T> initial, std::size_t capacity)
    {
        if (initial.size() > capacity || capacity > std::size_t(std::numeric_limits<int>::max() / 4))
        {
            throw std::length_error("DynamicLIS: invalid capacity");
        }
        state_ = std::make_unique<State>(initial, capacity);
    }
    DynamicLIS(const DynamicLIS &other) : DynamicLIS(other.values(), other.capacity())
    {
    }
    DynamicLIS &operator=(const DynamicLIS &other)
    {
        if (this != &other)
        {
            *this = DynamicLIS(other);
        }
        return *this;
    }
    DynamicLIS(DynamicLIS &&) noexcept = default;
    DynamicLIS &operator=(DynamicLIS &&) noexcept = default;
    [[nodiscard]] std::size_t size() const noexcept
    {
        return state_ ? state_->count : 0;
    }
    [[nodiscard]] bool empty() const noexcept
    {
        return size() == 0;
    }
    [[nodiscard]] std::size_t capacity() const noexcept
    {
        return state_ ? state_->limit : 0;
    }
    [[nodiscard]] std::size_t length() const noexcept
    {
        return state_ ? std::size_t(state_->sets.size(state_->blocks.back().output)) : 0;
    }
    [[nodiscard]] T get(std::size_t i) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= size())
        {
            throw std::out_of_range("DynamicLIS: get position");
        }
#endif
        auto block = state_->locate(i, false);
        return state_->blocks[block].items[i];
    }
    [[nodiscard]] std::vector<T> values() const
    {
        std::vector<T> result;
        if (state_)
        {
            result.reserve(size());
            for (const auto &block : state_->blocks)
            {
                result.insert(result.end(), block.items.begin(), block.items.end());
            }
        }
        return result;
    }
    void insert(std::size_t i, T x)
    {
        edit(i, false, x);
    }
    void erase(std::size_t i)
    {
        edit(i, true, std::nullopt);
    }
    void set(std::size_t i, T x)
    {
        edit(i, true, x);
    }
};

template <class T>
DynamicLIS(const std::vector<T> &) -> DynamicLIS<T>;
template <class T>
DynamicLIS(const std::vector<T> &, std::size_t) -> DynamicLIS<T>;
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>

int main()
{
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    std::size_t n, q, capacity;
    std::cin >> n >> q >> capacity;
    std::vector<std::int64_t> a(n);
    for (auto &x : a)
    {
        std::cin >> x;
    }
    sirkit::DynamicLIS lis(a, capacity);
    std::cout << lis.length() << '\n';
    for (std::size_t j = 0; j < q; ++j)
    {
        int op;
        std::size_t pos;
        std::cin >> op >> pos;
        if (op == 1)
        {
            lis.erase(pos);
        }
        else
        {
            std::int64_t x;
            std::cin >> x;
            if (op == 0)
            {
                lis.insert(pos, x);
            }
            else
            {
                lis.set(pos, x);
            }
        }
        std::cout << lis.length() << '\n';
    }
}
