// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Pair_Product_Order.cpp
// 参考（単調行列の選択）: https://doi.org/10.1016/0020-0190(85)90123-1
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/pair_product_order.md
//
// API一覧
// PairProductOrder(values): i<jの積を扱う。PairProductOrder(left,right): 各列から一つ選んだ積を扱う。
// 各列はint64_tで長さはUINT32_MAX以下。同値も添字で区別。総要素数nに対し構築O(n+1)時間・領域。
// size()/empty(): 組の総数と空判定。O(1)。コピーは独立、移動元は空。
// count_below(x)/count_at_most(x)/count_equal(x): 数学的な積がx未満、以下、等しい組数。O(n+1)時間、O(1)追加領域。
// kth_smallest(rank)/kth_largest(rank): 昇順・降順のrank番目の積。二分探索でO(64(n+1))時間、O(1)追加領域。
// kth_smallest_fast(rank)/kth_largest_fast(rank): 単調行列と二分探索を使い分ける。最悪O(n+1)時間・追加領域。
// 順位は全て1始まり。範囲外ならnullopt。選んだ積がint64_tの範囲外ならoverflow_error。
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

#ifndef SIRKIT_PAIR_PRODUCT_ORDER_DEFINED
#define SIRKIT_PAIR_PRODUCT_ORDER_DEFINED

namespace detail
{
inline void check_pair_product_length(std::uint64_t length)
{
    if (length > std::numeric_limits<std::uint32_t>::max())
    {
        throw std::length_error("PairProductOrder: input is too long");
    }
}

inline constexpr std::uint64_t product_magnitude(std::int64_t negative) noexcept
{
    return std::uint64_t{0} - static_cast<std::uint64_t>(negative);
}

struct ProductMagnitudes
{
    std::vector<std::uint64_t> positive, negative;

    ProductMagnitudes() = default;

    explicit ProductMagnitudes(std::span<const std::int64_t> values)
    {
        check_pair_product_length(values.size());
        std::size_t pos = 0, neg = 0;
        for (const auto v : values)
        {
            pos += v > 0;
            neg += v < 0;
        }
        if (pos + neg == 0) return;
        // Ordered input already separates the signs. Read both groups
        // directly in order of increasing magnitude, skipping any zeros.
        if (pos && neg)
        {
            const bool descending = values.front() > 0;
            if (descending ? std::is_sorted(values.rbegin(), values.rend())
                           : std::is_sorted(values.begin(), values.end()))
            {
                negative.resize(neg);
                if (descending)
                {
                    positive.assign(values.rend() - pos, values.rend());
                    std::transform(values.end() - neg, values.end(), negative.begin(), product_magnitude);
                }
                else
                {
                    positive.assign(values.end() - pos, values.end());
                    std::transform(values.rend() - neg, values.rend(), negative.begin(), product_magnitude);
                }
                return;
            }
        }
        if (pos == values.size()) positive.assign(values.begin(), values.end());
        else if (neg == values.size())
        {
            negative.resize(neg);
            std::transform(values.begin(), values.end(), negative.begin(), product_magnitude);
        }
        else if (pos + neg < values.size() / 4)
        {
            positive.reserve(pos);
            negative.reserve(neg);
            auto it = values.begin();
            while (it != values.end())
            {
                it = std::find_if(it, values.end(), [](auto v) { return v != 0; });
                if (it == values.end()) break;
                const auto v = *it++;
                if (v < 0) negative.push_back(product_magnitude(v));
                else positive.push_back(static_cast<std::uint64_t>(v));
            }
        }
        else
        {
            // The extra slot permits both stores after either side fills.
            // Only the cursor of the matching sign advances. Zeros advance neither.
            positive.resize(pos + 1);
            negative.resize(neg + 1);
            std::size_t i = 0, j = 0;
            for (const auto v : values)
            {
                positive[i] = static_cast<std::uint64_t>(v);
                negative[j] = product_magnitude(v);
                i += v > 0;
                j += v < 0;
            }
            positive.pop_back();
            negative.pop_back();
        }
        sort_pair_values(positive);
        sort_pair_values(negative);
    }

    [[nodiscard]] std::uint64_t nonzero_count() const noexcept
    {
        return positive.size() + negative.size();
    }
};

inline constexpr std::uint64_t product_choose_two(std::uint64_t n) noexcept
{
    return n < 2 ? 0 : n * (n - 1) / 2;
}

template <bool Distinct>
inline std::uint64_t count_product_grid(std::span<const std::uint64_t> rows,
                                        std::span<const std::uint64_t> columns,
                                        std::uint64_t bound) noexcept
{
    using U = std::uint64_t;
    if (rows.size() > columns.size()) std::swap(rows, columns);
    if (rows.size() <= std::size_t(Distinct)) return 0;
    if (columns[Distinct] > bound / rows.front()) return 0;
    if (columns.back() <= bound / rows[rows.size() - 1 - Distinct])
        return Distinct ? product_choose_two(rows.size()) : U(rows.size()) * columns.size();

    U result = 0;
    std::size_t end = columns.size();
    if constexpr (!Distinct)
    {
        // The accepted prefix shrinks monotonically. Probe backward at
        // exponentially increasing distances for very thin rectangles.
        if (end / rows.size() >= 256)
        {
            for (auto row : rows)
            {
                const U limit = bound / row;
                if (columns.front() > limit) break;
                std::size_t step = 1, last = end;
                while (columns[end - step] > limit)
                {
                    last = end - step;
                    step = std::min(step, end - step) + step;
                }
                end = std::upper_bound(columns.begin() + (end - step), columns.begin() + last, limit)
                      - columns.begin();
                result += end;
            }
            return result;
        }
    }
    // Limit the active rectangle before testing whether multiplication is safe.
    end = std::upper_bound(columns.begin(), columns.end(), bound / rows.front()) - columns.begin();
    const auto n = std::size_t(std::upper_bound(rows.begin(), rows.end(), bound / columns.front()) - rows.begin());
    // Count the rows that accept the entire remaining column range at once.
    const auto full = std::size_t(std::upper_bound(rows.begin(), rows.begin() + n,
        bound / columns[end - 1]) - rows.begin());
    result = U(full) * end;
    if constexpr (Distinct) result -= U(full) * (full + U(1)) / 2;
    if constexpr (!Distinct)
    {
        if (end / n >= 16)
        {
            for (std::size_t i = full; i < n; ++i)
            {
                const U limit = bound / rows[i];
                while (end >= 16 && columns[end - 16] > limit) end -= 16;
                // The first column fits every row before n.
                while (columns[end - 1] > limit) --end;
                result += end;
            }
            return result;
        }
    }
    if (rows[n - 1] <= std::numeric_limits<U>::max() / columns[end - 1])
    {
        for (std::size_t i = full; i < n; ++i)
        {
            const auto begin = Distinct ? i + 1 : 0;
            if (begin >= end) break;
            while (end > begin && rows[i] * columns[end - 1] > bound) --end;
            result += end - begin;
        }
        return result;
    }
    for (std::size_t i = full; i < n; ++i)
    {
        const auto begin = Distinct ? i + 1 : 0;
        if (begin >= end) break;
        const U limit = bound / rows[i];
        while (end > begin && columns[end - 1] > limit) --end;
        result += end - begin;
    }
    return result;
}

inline std::uint64_t count_magnitude_products(std::span<const std::uint64_t> rows,
                                              std::span<const std::uint64_t> columns,
                                              std::uint64_t bound) noexcept
{
    return count_product_grid<false>(rows, columns, bound);
}

inline std::uint64_t count_distinct_magnitude_products(std::span<const std::uint64_t> magnitudes,
                                                       std::uint64_t bound) noexcept
{
    return count_product_grid<true>(magnitudes, magnitudes, bound);
}

// Arithmetic stays unsigned until we know that the result is representable.
// Zero is strictly below all cells. UINT64_MAX (also for padding or overflow)
// is above every magnitude that fits either sign of an int64_t.
template<bool Triangle>
struct ProductGrid
{
    using U = std::uint64_t;
    std::span<const U> x, y;
    U rows() const { return x.size() - Triangle; }
    U cols() const { return y.size() - Triangle; }
    U count() const
    {
        if constexpr (Triangle)
            return product_choose_two(y.size()) - product_choose_two(y.size() - x.size() + 1);
        else
            return U(x.size()) * y.size();
    }

    static U multiply(U a, U b)
    {
        return a > UINT64_MAX / b ? UINT64_MAX : a * b;
    }

    U minimum() const { return multiply(x.front(), y[Triangle]); }
    U maximum() const { return multiply(x[rows() - 1], y.back()); }

    U at(U i, U j) const
    {
        if constexpr (Triangle)
        {
            j += i + 1;
            if (j >= y.size()) return UINT64_MAX;
        }
        return multiply(x[i], y[j]);
    }

    U select(U k) const
    {
        const auto low = minimum();
        if (low == maximum()) return low;
        return *sorted_matrix_select(rows(), cols(), k, [*this](U i, U j) { return at(i, j); });
    }
};

// Keep the shorter sides together unless the joined rectangle would
// exceed the matrix API's limit. Both input partitions always fit as-is.
inline std::pair<bool, bool> product_grid_transposes(std::uint64_t r, std::uint64_t c,
                                                    std::uint64_t s, std::uint64_t d)
{
    const bool fits = std::max(r, c) + std::max(s, d) <= UINT32_MAX;
    return {fits && r > c, fits && s > d};
}

template<bool Triangle>
std::uint64_t select_product_grid(ProductGrid<Triangle> a, ProductGrid<Triangle> b,
                                  std::uint64_t front, std::uint64_t back)
{
    using U = std::uint64_t;
    const U k = front < back ? front : a.count() + b.count() - 1 - back;
    if (!b.count()) return a.select(k);
    if (!a.count()) return b.select(k);
    if (a.minimum() > b.minimum()) std::swap(a, b);
    if (a.maximum() <= b.minimum())
        return k < a.count() ? a.select(k) : b.select(k - a.count());

    if constexpr (!Triangle)
    {
        const auto [flip_a, flip_b] = product_grid_transposes(a.rows(), a.cols(), b.rows(), b.cols());
        if (flip_a) std::swap(a.x, a.y);
        if (flip_b) std::swap(b.x, b.y);
    }

    // [ 0     a   ]  is sorted in both directions. Include the leading
    // [ b     MAX ]  zeros once when converting the rank.
    const auto cell = [&](U i, U j) -> U {
        if (i < a.rows()) return j < b.cols() ? 0 : a.at(i, j - b.cols());
        return j >= b.cols() ? UINT64_MAX : b.at(i - a.rows(), j);
    };
    return *sorted_matrix_select(a.rows() + b.rows(), a.cols() + b.cols(), a.rows() * b.cols() + k, cell);
}
} // namespace detail

class PairProductOrder
{
public:
    explicit PairProductOrder(std::span<const std::int64_t> values)
        : left_(values), distinct_(true), pair_count_(detail::product_choose_two(values.size())),
          negative_pairs_(static_cast<std::uint64_t>(left_.negative.size()) * left_.positive.size()),
          zero_pairs_(pair_count_ - detail::product_choose_two(left_.nonzero_count()))
    {
    }

    PairProductOrder(std::span<const std::int64_t> left, std::span<const std::int64_t> right)
        : left_(left),
          square_(left.size() == right.size() &&
                  (left.data() == right.data() || std::equal(left.begin(), left.end(), right.begin()))),
          right_(square_ ? detail::ProductMagnitudes{} : detail::ProductMagnitudes(right)),
          pair_count_(static_cast<std::uint64_t>(left.size()) * right.size()),
          negative_pairs_(static_cast<std::uint64_t>(left_.negative.size()) * second().positive.size() +
                          static_cast<std::uint64_t>(left_.positive.size()) * second().negative.size()),
          zero_pairs_(pair_count_ - left_.nonzero_count() * second().nonzero_count())
    {
    }

    PairProductOrder(const PairProductOrder &) = default;

    PairProductOrder(PairProductOrder &&other) noexcept
    {
        swap_state(other);
    }

    PairProductOrder &operator=(PairProductOrder other) noexcept
    {
        swap_state(other);
        return *this;
    }

    [[nodiscard]] std::uint64_t size() const noexcept
    {
        return pair_count_;
    }

    [[nodiscard]] bool empty() const noexcept { return size() == 0; }

    [[nodiscard]] std::uint64_t count_below(std::int64_t bound) const noexcept
    {
        if (bound == INT64_MIN)
            return negative_pairs_ - negative_magnitudes_at_most(detail::product_magnitude(bound));
        return count_at_most(bound - 1);
    }

    [[nodiscard]] std::uint64_t count_equal(std::int64_t value) const noexcept
    {
        if (value == 0) return zero_pairs_;
        return count_at_most(value) - count_below(value);
    }

    [[nodiscard]] std::uint64_t count_at_most(std::int64_t bound) const noexcept
    {
        if (bound < 0)
        {
            return negative_pairs_ - negative_magnitudes_at_most(detail::product_magnitude(bound) - 1);
        }
        const auto limit = static_cast<std::uint64_t>(bound);
        const auto zero_or_negative = zero_pairs_ + negative_pairs_;
        if (distinct_)
        {
            return zero_or_negative + detail::count_distinct_magnitude_products(left_.positive, limit) +
                   detail::count_distinct_magnitude_products(left_.negative, limit);
        }
        return zero_or_negative + detail::count_magnitude_products(left_.positive, second().positive, limit) +
               detail::count_magnitude_products(left_.negative, second().negative, limit);
    }

    [[nodiscard]] std::optional<std::int64_t> kth_smallest(std::uint64_t rank) const
    {
        if (rank == 0 || rank > size())
        {
            return std::nullopt;
        }
        if (rank > negative_pairs_ && rank <= negative_pairs_ + zero_pairs_) return 0;
        constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
        constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
        auto low = rank <= negative_pairs_ ? minimum : std::int64_t{0};
        auto high = rank <= negative_pairs_ ? std::int64_t{-1} : maximum;
        // Use the largest possible absolute product to bound both signs.
        const auto largest = [](const detail::ProductMagnitudes &a) {
            return std::max(a.positive.empty() ? std::uint64_t{} : a.positive.back(),
                            a.negative.empty() ? std::uint64_t{} : a.negative.back());
        };
        const auto a = largest(left_), b = distinct_ ? a : largest(second());
        if (a <= std::uint64_t(maximum) / b)
        {
            if (rank <= negative_pairs_) low = -std::int64_t(a * b);
            else high = std::int64_t(a * b);
        }
        else if (low == minimum && rank <= negative_pairs_ - negative_magnitudes_at_most(detail::product_magnitude(minimum)))
        {
            throw std::overflow_error("PairProductOrder: product below int64_t range");
        }
        else if (high == maximum && rank > count_at_most(maximum))
        {
            throw std::overflow_error("PairProductOrder: product above int64_t range");
        }
        while (low < high)
        {
            const auto middle = std::midpoint(low, high);
            if (count_at_most(middle) < rank)
            {
                low = middle + 1;
            }
            else
            {
                high = middle;
            }
        }
        return low;
    }

    [[nodiscard]] std::optional<std::int64_t> kth_largest(std::uint64_t rank) const
    {
        if (!rank || rank > size()) return std::nullopt;
        return kth_smallest(size() - rank + 1);
    }

    [[nodiscard]] std::optional<std::int64_t> kth_smallest_fast(std::uint64_t rank) const
    {
        if (!rank || rank > size()) return std::nullopt;
        if (negative_pairs_ < rank && rank <= negative_pairs_ + zero_pairs_) return 0;

        using U = std::uint64_t;
        const bool negative = rank <= negative_pairs_;
        // In a Cartesian square every negative pair has its transposed
        // copy. Keep a single rectangle and halve both zero-based ranks.
        const U front = negative ? (negative_pairs_ - rank) >> square_
                                 : rank - (negative_pairs_ + zero_pairs_) - 1;
        const U back = negative ? (rank - 1) >> square_ : size() - rank;
        // Keep only the first or last k factors on each side. The i<j case
        // needs one extra because a factor cannot pair with itself.
        const U count = std::min(front, back) + 1;
        const U length = std::max(left_.nonzero_count(), right_.nonzero_count());
        // For small inputs, try bisection first. Avoid recursive selection and temporary
        // storage unless the rank already reduces the table to a tiny corner.
        if (length <= 1024 && count >= 32) return kth_smallest(rank);
        const auto trim = [&](std::span<const U> v, U keep) {
            if (v.size() <= keep) return v;
            return front < back ? v.first(keep) : v.last(keep);
        };
        U selected;
        if (distinct_ && !negative)
        {
            const auto pos = trim(left_.positive, count + 1);
            const auto neg = trim(left_.negative, count + 1);
            // All pairs of the first q+1 factors precede every row i >= q.
            // A power of two above sqrt(2*front) suffices for q.
            const U cap = front < back ? (U(1) << ((std::bit_width(2 * front) + 1) / 2)) : length;
            const auto rows = [cap](std::span<const U> v) { return v.first(std::min<U>(v.size(), cap + 1)); };
            // If magnitudes cluster, most bisection steps reject or accept
            // a whole grid. Selection instead examines the narrow band.
            const auto large = pos.size() >= neg.size() ? pos : neg;
            if (count >= length && large.back() - large.front() <= large.back() / 8)
                return kth_smallest(rank);
            selected = detail::select_product_grid<true>({rows(pos), pos}, {rows(neg), neg}, front, back);
        }
        else
        {
            const auto pos = trim(left_.positive, count);
            auto neg = trim(left_.negative, count);
            std::span<const U> rp, rn;
            if (distinct_ || (negative && square_))
            {
                rp = std::exchange(neg, {});
            }
            else
            {
                const auto &other = second();
                rp = trim(negative ? other.negative : other.positive, count);
                rn = trim(negative ? other.positive : other.negative, count);
            }
            // With few rows a threshold can be counted with a short sequence
            // of searches. Avoid rescanning those rows at every recursion level.
            const U rows = std::min(pos.size(), rp.size()) + std::min(neg.size(), rn.size());
            const U cols = (pos.empty() || rp.empty() ? 0 : std::max(pos.size(), rp.size()))
                         + (neg.empty() || rn.empty() ? 0 : std::max(neg.size(), rn.size()));
            if (rows <= 4096 && cols >= 16 * rows && count >= length / 4) return kth_smallest(rank);
            selected = detail::select_product_grid<false>({pos, rp}, {neg, rn}, front, back);
        }
        if (selected > U(INT64_MAX) + negative)
            throw std::overflow_error("PairProductOrder: product out of range");
        return std::int64_t(negative ? 0 - selected : selected);
    }

    [[nodiscard]] std::optional<std::int64_t> kth_largest_fast(std::uint64_t rank) const
    {
        if (!rank || rank > size()) return std::nullopt;
        return kth_smallest_fast(size() - rank + 1);
    }

private:
    void swap_state(PairProductOrder &other) noexcept
    {
        std::swap(left_, other.left_);
        std::swap(right_, other.right_);
        std::swap(square_, other.square_);
        std::swap(distinct_, other.distinct_);
        std::swap(pair_count_, other.pair_count_);
        std::swap(negative_pairs_, other.negative_pairs_);
        std::swap(zero_pairs_, other.zero_pairs_);
    }

    [[nodiscard]] std::uint64_t negative_magnitudes_at_most(std::uint64_t limit) const noexcept
    {
        if (distinct_ || square_)
        {
            return (square_ ? 2 : 1) * detail::count_magnitude_products(left_.negative, left_.positive, limit);
        }
        return detail::count_magnitude_products(left_.negative, right_.positive, limit) +
               detail::count_magnitude_products(left_.positive, right_.negative, limit);
    }

    const detail::ProductMagnitudes &second() const noexcept
    {
        return square_ ? left_ : right_;
    }

    detail::ProductMagnitudes left_;
    bool distinct_ = false, square_ = false;
    detail::ProductMagnitudes right_;
    std::uint64_t pair_count_ = 0, negative_pairs_ = 0, zero_pairs_ = 0;
};
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
