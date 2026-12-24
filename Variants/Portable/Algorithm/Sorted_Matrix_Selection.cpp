// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Sorted_Matrix_Selection.cpp
// 参考（Mirzaian–Arjomandi の選択法）: https://doi.org/10.1016/0020-0190(85)90123-1
// 参考（間引きによる順位の評価）: https://chaoxu.prof/posts/2014-04-02-selection-in-a-sorted-matrix.html
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/sorted_matrix_selection.md
//
// API一覧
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
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
