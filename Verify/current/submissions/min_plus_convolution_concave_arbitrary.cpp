#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 769ea754decf561f9840f4d4213584998b5d62f30be36cfcaf7aac6f097b8d0d
// Verify: https://judge.yosupo.jp/problem/min_plus_convolution_concave_arbitrary
// Submission: https://judge.yosupo.jp/submission/425836

// Library: Algorithm/Concave_Min_Plus_Convolution.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/concave_min_plus_convolution.md
//
// API一覧
// min_plus_convolution_concave_arbitrary(a,b): kごとにmin(a[i]+b[j]) (i+j=k)を返す。
// aは隣接差分が非増加の凹数列、bは任意。int64_tで和が表現可能であること。片方が空なら空。
// n=a.size()、m=b.size()。結果の長さはINT_MAX以下。O(n+m log log(min(n,m)+3))時間、結果以外O(min(n,m)+1)領域。
//
// [同梱の行最小値探索]
// 参考: https://ei1333.github.io/library/dp/monotone-minima.hpp
// 参考: https://ei1333.github.io/library/dp/smawk.hpp
// 参考: https://info.atcoder.jp/entry/algorithm_lectures/min_plus_convolution
// monotone_minima(h,w,better): 各行の最左最適列が非減少な行列。O(h+w log(h+1))時間・O(h)領域。
// smawk(h,w,better): 部分行列でも最左最適列が非減少な行列。O(h+w)時間・領域。
// better(i,j,k)は行iでkがjより真に良いときtrue。0始まり。列が0なら各行-1。h,w>=0。
// min_plus_convolution_convex_arbitrary(a,b): aが凸。O(|a|+|b|)時間・領域。
// min_plus_convolution_convex_convex(a,b): a,bが凸。O(|a|+|b|)時間、結果以外O(1)領域。
// 凸は隣接差分が非減少。min-plusの和と大小比較はTで丸めず正確に扱えること。片方が空なら空列。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_MONGE_OPTIMIZATION_DEFINED
#define SIRKIT_MONGE_OPTIMIZATION_DEFINED

namespace detail
{
inline void CheckMongeDimensions([[maybe_unused]] int height, [[maybe_unused]] int width)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (height < 0 || width < 0)
    {
        throw std::invalid_argument("row minima: negative dimensions");
    }
#endif
}

template <class Compare>
void SmawkRows(const std::vector<int> &rows, const std::vector<int> &columns, Compare &better, std::vector<int> &answer)
{
    if (rows.empty())
    {
        return;
    }
    std::vector<int> candidates;
    candidates.reserve(std::min(rows.size(), columns.size()));
    for (int column : columns)
    {
        // 現在の列数に対応する行で、右の列に負けた列を除く。
        while (!candidates.empty() && better(rows[candidates.size() - 1], candidates.back(), column))
        {
            candidates.pop_back();
        }
        if (candidates.size() < rows.size())
        {
            candidates.push_back(column);
        }
    }

    std::vector<int> odd;
    odd.reserve(rows.size() / 2);
    for (std::size_t i = 1; i < rows.size(); i += 2)
    {
        odd.push_back(rows[i]);
    }
    SmawkRows(odd, candidates, better, answer);

    std::size_t left = 0, right = 0;
    for (std::size_t i = 0; i < rows.size(); i += 2)
    {
        const int row = rows[i];
        if (i + 1 < rows.size())
        {
            while (candidates[right] != answer[rows[i + 1]])
            {
                ++right;
            }
        }
        else
        {
            right = candidates.size() - 1;
        }
        int best = candidates[left];
        for (std::size_t j = left + 1; j <= right; ++j)
        {
            if (better(row, best, candidates[j]))
            {
                best = candidates[j];
            }
        }
        answer[row] = best;
        left = right;
    }
}

inline int CheckedMinPlusLength(std::size_t n, std::size_t m)
{
    constexpr auto kLimit = static_cast<std::size_t>(std::numeric_limits<int>::max());
    if (n > kLimit || m > kLimit - n + 1)
    {
        throw std::length_error("min-plus convolution: result length");
    }
    return static_cast<int>(n + m - 1);
}
} // namespace detail

template <class Compare>
std::vector<int> monotone_minima(int height, int width, Compare better)
{
    detail::CheckMongeDimensions(height, width);
    std::vector<int> answer(height, -1);
    if (width == 0)
    {
        return answer;
    }
    const auto solve = [&](const auto &self, int top, int bottom, int left, int right) -> void
    {
        if (top == bottom)
        {
            return;
        }
        const int row = std::midpoint(top, bottom);
        int best = left;
        for (int column = left + 1; column <= right; ++column)
        {
            if (better(row, best, column))
            {
                best = column;
            }
        }
        answer[row] = best;
        self(self, top, row, left, best);
        self(self, row + 1, bottom, best, right);
    };
    solve(solve, 0, height, 0, width - 1);
    return answer;
}

template <class Compare>
std::vector<int> smawk(int height, int width, Compare better)
{
    detail::CheckMongeDimensions(height, width);
    std::vector<int> answer(height, -1);
    if (height == 0 || width == 0)
    {
        return answer;
    }
    std::vector<int> rows(height), columns(width);
    std::iota(rows.begin(), rows.end(), 0);
    std::iota(columns.begin(), columns.end(), 0);
    detail::SmawkRows(rows, columns, better, answer);
    return answer;
}

template <class T>
std::vector<T> min_plus_convolution_convex_arbitrary(const std::vector<T> &a, const std::vector<T> &b)
{
    if (a.empty() || b.empty())
    {
        return {};
    }
    const int length = detail::CheckedMinPlusLength(a.size(), b.size());
    const int n = static_cast<int>(a.size()), m = static_cast<int>(b.size());
    const auto category = [n](int index)
    {
        // 有効列、右側の範囲外、左側の範囲外の順。同じ側では有効範囲に近い列が良い。
        if (index < 0)
        {
            return 1;
        }
        return index < n ? 0 : 2;
    };
    const auto indices = smawk(length, m, [&](int row, int current, int candidate)
                               {
                                   const int left_index = row - current, right_index = row - candidate;
                                   const int left_class = category(left_index), right_class = category(right_index);
                                   if (left_class != right_class)
                                   {
                                       return right_class < left_class;
                                   }
                                   if (left_class != 0)
                                   {
                                       return left_class == 2; // SMAWKの比較はcurrent < candidate。
                                   }
                                   return a[right_index] + b[candidate] < a[left_index] + b[current];
                               });
    std::vector<T> result;
    result.reserve(length);
    for (int i = 0; i < length; ++i)
    {
        result.push_back(a[i - indices[i]] + b[indices[i]]);
    }
    return result;
}

template <class T>
std::vector<T> min_plus_convolution_convex_convex(const std::vector<T> &a, const std::vector<T> &b)
{
    if (a.empty() || b.empty())
    {
        return {};
    }
    std::vector<T> result;
    result.reserve(detail::CheckedMinPlusLength(a.size(), b.size()));
    std::size_t i = 0, j = 0;
    result.push_back(a[i] + b[j]);
    while (i + 1 < a.size() && j + 1 < b.size())
    {
        // 差の値を計算せず、候補となる和で次の傾きを比較する。
        if (a[i + 1] + b[j] < a[i] + b[j + 1])
        {
            ++i;
        }
        else
        {
            ++j;
        }
        result.push_back(a[i] + b[j]);
    }
    while (++i < a.size())
    {
        result.push_back(a[i] + b[j]);
    }
    while (++j < b.size())
    {
        result.push_back(a.back() + b[j]);
    }
    return result;
}

#endif


} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <algorithm>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstddef>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstdint>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <limits>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <numeric>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <span>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <stdexcept>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

#ifndef SIRKIT_CONCAVE_MIN_PLUS_CONVOLUTION_DEFINED
#define SIRKIT_CONCAVE_MIN_PLUS_CONVOLUTION_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline bool ConcaveSteps(std::int64_t a, std::int64_t b, std::int64_t c)
{
    const auto left_nonnegative = b >= a;
    const auto right_nonnegative = c >= b;
    if (left_nonnegative != right_nonnegative)
    {
        return left_nonnegative;
    }
    // 符号が同じなら、64ビットの剰余表現でも差分の大小は保たれる。
    const auto left = static_cast<std::uint64_t>(b) - static_cast<std::uint64_t>(a);
    const auto right = static_cast<std::uint64_t>(c) - static_cast<std::uint64_t>(b);
    return left >= right;
}

inline bool ConcaveSumFits(std::int64_t x, std::int64_t y)
{
    if (x >= 0)
    {
        return y <= std::numeric_limits<std::int64_t>::max() - x;
    }
    return y >= std::numeric_limits<std::int64_t>::min() - x;
}

// Step=-1 は両方の列と出力を末尾からたどる。行 k、列 j の値は a[k-j]+b[j]。
// j の降順で比較し、同値なら大きい j を優先する。
template <int Step>
struct ConcaveRows
{
    const std::int64_t *a;
    const std::int64_t *b;
    std::int64_t *result;
    int affine = 1;

    std::int64_t cost(int row, int col) const
    {
        return a[Step * (row - col)] + b[Step * col];
    }

    void apply(int from, int to, int col) const
    {
        for (int row = from; row < to; ++row)
        {
            result[Step * row] = std::min(result[Step * row], cost(row, col));
        }
    }

    // 全ての行で有効な列だけを受け取る。端の2行の最適列の間だけを調べればよい。
    void rectangle(int from, int to, std::span<const int> cols) const
    {
        int left = 0, right = 0;
        for (int i = 1; i < static_cast<int>(cols.size()); ++i)
        {
            if (cost(from, cols[i]) < cost(from, cols[left]))
            {
                left = i;
            }
            if (cost(to - 1, cols[i]) < cost(to - 1, cols[right]))
            {
                right = i;
            }
        }
        // 先頭行で既により小さい値を与えた列は、ここで扱う列より添字が小さい。
        if (cost(from, cols[left]) > result[Step * from])
        {
            return;
        }
        if (right - left < 3)
        {
            for (int i = left; i <= right; ++i)
            {
                apply(from, to, cols[i]);
            }
            return;
        }
        const auto best = smawk(to - from, right - left + 1, [&](int row, int j, int k)
                                {
                                    return cost(from + row, cols[left + k]) < cost(from + row, cols[left + j]);
                                });
        for (int k = from; k < to; ++k)
        {
            result[Step * k] = std::min(result[Step * k], cost(k, cols[left + best[k - from]]));
        }
    }

    int min_col(int row, int lo, int hi) const
    {
        auto best = cost(row, lo);
        for (int j = lo + 1; j <= hi; ++j)
        {
            best = std::min(best, cost(row, j));
        }
        while (cost(row, hi) != best)
        {
            --hi;
        }
        return hi;
    }

    // 列 [from,top) が行 [top,end) で最適になれるかを調べる。
    // 常に有効な start と top も比較に使う。区画外の列は自分の区画で処理する。
    std::vector<int> candidates(int start, int from, int top, int end) const
    {
        const int first = min_col(top, from, top);
        if (cost(top, start) < cost(top, first))
        {
            return {};
        }
        int last = min_col(end - 1, from, first);
        if (cost(end - 1, start) < cost(end - 1, last))
        {
            last = start;
        }
        if (first == last)
        {
            if (first == top)
            {
                return {};
            }
            return {first};
        }

        // 両端の最適列の優劣が入れ替わる隣接2行。両方で負ける中間列は不要。
        int low = top, high = end - 1;
        while (high - low > 1)
        {
            const int mid = std::midpoint(low, high);
            if (cost(mid, first) <= cost(mid, last))
            {
                low = mid;
            }
            else
            {
                high = mid;
            }
        }
        std::vector<int> kept;
        const auto x = cost(low, first), y = cost(high, last);
        for (int j = std::min(first, top - 1); j >= std::max(from, last); --j)
        {
            if (cost(low, j) <= x || cost(high, j) <= y)
            {
                kept.push_back(j);
            }
        }
        return kept;
    }

    // 行と列を同じ幅に分け、対角より下の長方形をまとめて処理する。
    void distribute(int start, int end, int width, std::vector<std::vector<int>> &by_row) const
    {
        const int blocks = static_cast<int>(by_row.size());
        for (int i = blocks - 2; i >= 0; --i)
        {
            const int from = start + i * width;
            const int top = from + width;
            const auto cols = candidates(start, from, top, end);
            if (cols.empty())
            {
                continue;
            }
            if (cols.size() == 1)
            {
                for (int t = i + 1; t < blocks; ++t)
                {
                    by_row[t].push_back(cols.front());
                }
                continue;
            }
            // 後続の各行ブロックの先頭と末尾だけを一度の SMAWK で調べる。
            const int count = blocks - i - 1;
            const auto best = smawk(2 * count, static_cast<int>(cols.size()), [&](int row, int j, int k)
                                    {
                                        int r = top + (row / 2) * width;
                                        if (row % 2)
                                        {
                                            r += std::min(width, end - r) - 1;
                                        }
                                        return cost(r, cols[k]) < cost(r, cols[j]);
                                    });
            for (int t = 0; t < count; ++t)
            {
                for (int j = best[2 * t]; j <= best[2 * t + 1]; ++j)
                {
                    by_row[i + 1 + t].push_back(cols[j]);
                }
            }
        }
    }

    void triangle(int start, int size) const
    {
        const int end = start + size;
        if (start != 0)
        {
            bool needed = false;
            for (int j = start; j < end; ++j)
            {
                needed |= cost(j, j) <= result[Step * j];
            }
            if (!needed)
            {
                return;
            }
        }
        // a の等差部分では、既存の候補は全て同じだけ変化する。
        if (size <= affine)
        {
            auto best = cost(start, start);
            result[Step * start] = std::min(result[Step * start], best);
            if (size > 1)
            {
                // 差が int64_t に収まらなくても、更新後の和は必ず収まる。
                const auto delta = static_cast<std::uint64_t>(a[Step]) - a[0];
                for (int j = start + 1; j < end; ++j)
                {
                    best = std::min(cost(j, j), static_cast<std::int64_t>(best + delta));
                    result[Step * j] = std::min(result[Step * j], best);
                }
            }
            return;
        }
        if (size <= 64)
        {
            for (int j = start; j < end; ++j)
            {
                // 初出の行で既存の列に負ければ、後続の行でも勝てない。
                if (cost(j, j) <= result[Step * j])
                {
                    apply(j, end, j);
                }
            }
            return;
        }
        int width = 4;
        while (width < 4 * (size / width))
        {
            width *= 2;
        }
        width = std::max(width, affine);
        std::vector<std::vector<int>> by_row((size - 1) / width + 1);
        distribute(start, end, width, by_row);
        int row = start;
        for (const auto &cols : by_row)
        {
            const int next = row + std::min(width, end - row);
            if (!cols.empty())
            {
                rectangle(row, next, cols);
            }
            triangle(row, next - row);
            row = next;
        }
    }

    void solve(int cols)
    {
        if (cols > 1)
        {
            affine = 2;
            while (affine < cols &&
                   static_cast<std::uint64_t>(a[Step * affine]) - a[Step * (affine - 1)] ==
                       static_cast<std::uint64_t>(a[Step]) - a[0] &&
                   (a[Step * affine] >= a[Step * (affine - 1)]) == (a[Step] >= a[0]))
            {
                ++affine;
            }
        }
        triangle(0, cols);
    }
};

}

inline std::vector<std::int64_t> min_plus_convolution_concave_arbitrary(std::span<const std::int64_t> a,
                                                                        std::span<const std::int64_t> b)
{
    if (a.empty() || b.empty())
    {
        return {};
    }
    const auto length = static_cast<std::size_t>(/*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckedMinPlusLength(a.size(), b.size()));
#ifndef SKIP_RUNTIME_CHECKS
    for (std::size_t i = 2; i < a.size(); ++i)
    {
        if (!/*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ConcaveSteps(a[i - 2], a[i - 1], a[i]))
        {
            throw std::invalid_argument("min_plus_convolution_concave_arbitrary: first sequence is not concave");
        }
    }
#endif
    const auto amin = std::min(a.front(), a.back());
    const auto amax = *std::max_element(a.begin(), a.end());
    const auto bmin = *std::min_element(b.begin(), b.end());
    const auto bmax = *std::max_element(b.begin(), b.end());
    if (!/*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ConcaveSumFits(amin, bmin) || !/*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ConcaveSumFits(amax, bmax))
    {
        throw std::overflow_error("min_plus_convolution_concave_arbitrary: sum exceeds int64_t");
    }
    std::vector<std::int64_t> result(length, std::numeric_limits<std::int64_t>::max());
    constexpr std::size_t direct = 8;
    if (std::min(a.size(), b.size()) <= direct)
    {
        if (a.size() < b.size())
        {
            std::swap(a, b);
        }
        for (std::size_t j = 0; j < b.size(); ++j)
        {
            for (std::size_t i = 0; i < a.size(); ++i)
            {
                result[i + j] = std::min(result[i + j], a[i] + b[j]);
            }
        }
        return result;
    }
    // a のいずれかの端が常に使えるなら、端の候補に勝てない中央部をまとめて除ける。
    if (a.size() <= b.size())
    {
        const auto upper = std::max(a.front(), a.back()) + bmax;
        for (std::size_t t = 1; t <= direct; ++t)
        {
            if (std::min(a[t], a[a.size() - 1 - t]) + bmin >= upper)
            {
                for (std::size_t i = 0; i < t; ++i)
                {
                    const auto k = a.size() - 1 - i;
                    for (std::size_t j = 0; j < b.size(); ++j)
                    {
                        result[i + j] = std::min(result[i + j], a[i] + b[j]);
                        result[k + j] = std::min(result[k + j], a[k] + b[j]);
                    }
                }
                return result;
            }
        }
    }

    // b を長さ n 以下に区切る。各区画を左の三角形、中央の長方形、右の三角形に分ける。
    const int n = static_cast<int>(a.size());
    std::vector<std::int64_t> scratch;
    for (std::size_t j = 0; j < b.size(); j += a.size())
    {
        const int cols = static_cast<int>(std::min(a.size(), b.size() - j));
        // 前の区画と重なる出力は分けて求め、列の有効範囲が異なる値で枝刈りしない。
        auto *out = result.data() + j;
        if (j > 0)
        {
            scratch.assign(n, std::numeric_limits<std::int64_t>::max());
            out = scratch.data();
        }
        /*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ConcaveRows<1> forward{a.data(), b.data() + j, out};
        forward.solve(cols);
        if (cols < n)
        {
            std::vector<int> all(cols);
            std::iota(all.rbegin(), all.rend(), 0);
            for (int row = cols; row < n;)
            {
                const int next = row + std::min(n - row, std::max(1024, cols));
                forward.rectangle(row, next, all);
                row = next;
            }
        }
        if (j > 0)
        {
            for (int k = 0; k < n; ++k)
            {
                result[j + k] = std::min(result[j + k], scratch[k]);
            }
        }
        if (cols > 1)
        {
            /*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ConcaveRows<-1> reverse{a.data() + n - 1, b.data() + j + cols - 1,
                                                       result.data() + (j + n + cols - 2)};
            reverse.solve(cols - 1);
        }
    }
    return result;
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify support: Verify/current/common/unsigned_decimal_input.hpp
// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_DECIMAL_INPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_DECIMAL_INPUT_DEFINED

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>

// 空白区切りの10桁以内の非負整数。入力の末尾には空白がなくてもよい。
class VerifyUnsignedDecimalInput
{
    static constexpr std::size_t capacity = 1 << 17;
    unsigned char buffer_[capacity + 11];
    std::size_t pos_ = 0, end_ = 0;

    void refill()
    {
        if (pos_ > end_) throw std::runtime_error("missing integer");
        end_ -= pos_;
        std::memmove(buffer_, buffer_ + pos_, end_);
        pos_ = 0;
        end_ += std::fread(buffer_ + end_, 1, capacity - end_, stdin);
        std::memset(buffer_ + end_, 0, 11);
    }

public:
    // AtMostEightDigits は8桁以下と保証できる欄だけで指定する。
    template <bool AtMostEightDigits = false>
    std::uint32_t next()
    {
        for (;;)
        {
            if (pos_ + 11 > end_) refill();
            if (pos_ == end_) throw std::runtime_error("missing integer");
            if (buffer_[pos_] > ' ') break;
            ++pos_;
        }
        const auto *p = buffer_ + pos_;
        if (p[1] <= ' ')
        {
            pos_ += 2;
            return *p - '0';
        }
        std::uint32_t value = 0;
        if constexpr (std::endian::native == std::endian::little)
        {
            std::uint64_t word;
            std::memcpy(&word, p, 8);
            // 数字はビット4が立ち、空白・改行・タブ・番兵では立たない。
            const unsigned len = std::countr_zero(~word & 0x1010101010101010ULL) / 8;
            word <<= ((8 - len) * 8) & 63;
            word &= 0x0f0f0f0f0f0f0f0fULL;
            const auto pairs = (word * 10 + (word >> 8)) & 0x00ff00ff00ff00ffULL;
            const auto quads = (pairs * 100 + (pairs >> 16)) & 0x0000ffff0000ffffULL;
            value = static_cast<std::uint32_t>(quads) * 10000 + static_cast<std::uint32_t>(quads >> 32);
            p += len;
        }
        if constexpr (!AtMostEightDigits || std::endian::native != std::endian::little)
        {
            while (*p > ' ') value = value * 10 + (*p++ - '0');
        }
        pos_ = static_cast<std::size_t>(p - buffer_);
        ++pos_;
        return value;
    }
};
#endif

// Verify support: Verify/current/common/unsigned_decimal_line.hpp
// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_DECIMAL_LINE_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_DECIMAL_LINE_DEFINED

// Verify support: Verify/current/common/unsigned_decimal_output.hpp
// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_DECIMAL_OUTPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_DECIMAL_OUTPUT_DEFINED

#include <charconv>
#include <cstdint>
#include <cstring>

// out から20バイト以上書けること。末尾の次の位置を返す。
inline char *verify_write_unsigned(char *out, std::uint64_t value)
{
    struct Digits
    {
        char table[10000][4];
        constexpr Digits()
        {
            for (unsigned i = 0; i < 10000; ++i)
            {
                unsigned x = i;
                for (int j = 3; j >= 0; --j)
                {
                    table[i][j] = static_cast<char>('0' + x % 10);
                    x /= 10;
                }
            }
        }
    };
    static constexpr Digits digits;
    // 9〜16桁では下8桁を一度に分離し、4桁ずつ転記する。
    if (value >= 100'000'000 && value < 10'000'000'000'000'000ULL)
    {
        const unsigned high = value / 100'000'000;
        const unsigned low = value % 100'000'000;
        if (high >= 10000)
        {
            out = std::to_chars(out, out + 4, high / 10000).ptr;
            std::memcpy(out, digits.table[high % 10000], 4);
            out += 4;
        }
        else out = std::to_chars(out, out + 4, high).ptr;
        std::memcpy(out, digits.table[low / 10000], 4);
        std::memcpy(out + 4, digits.table[low % 10000], 4);
        return out + 8;
    }
    return std::to_chars(out, out + 20, value).ptr;

}
#endif

#include <array>
#include <cstddef>
#include <cstdio>

// 空列も含め、空白区切りの非負整数列を1行出力する。
template <class ValueAt>
bool verify_unsigned_line(std::size_t count, ValueAt value_at)
{
    std::array<char, 64 * 1024> buffer;
    char *out = buffer.data();
    for (std::size_t i = 0; i < count; ++i)
    {
        if (out > buffer.data() + buffer.size() - 22)
        {
            const auto bytes = static_cast<std::size_t>(out - buffer.data());
            if (std::fwrite(buffer.data(), 1, bytes, stdout) != bytes) return false;
            out = buffer.data();
        }
        if (i) *out++ = ' ';
        out = verify_write_unsigned(out, value_at(i));
    }
    *out++ = '\n';
    const auto bytes = static_cast<std::size_t>(out - buffer.data());
    return std::fwrite(buffer.data(), 1, bytes, stdout) == bytes;
}
#endif

#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    VerifyUnsignedDecimalInput input;
    const auto n = input.next<true>();
    const auto m = input.next<true>();
    std::vector<std::int64_t> a(n), b(m);
    for (auto &x : a) x = input.next();
    for (auto &x : b) x = input.next();
    const auto result = sirkit::min_plus_convolution_concave_arbitrary(a, b);
    return !verify_unsigned_line(result.size(), [&](std::size_t i) { return result[i]; });
}
