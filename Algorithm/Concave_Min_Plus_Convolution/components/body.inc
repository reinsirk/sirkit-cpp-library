#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <vector>

#ifndef SIRKIT_CONCAVE_MIN_PLUS_CONVOLUTION_DEFINED
#define SIRKIT_CONCAVE_MIN_PLUS_CONVOLUTION_DEFINED
namespace reinsirk::detail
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
    const auto length = static_cast<std::size_t>(::reinsirk::detail::CheckedMinPlusLength(a.size(), b.size()));
#ifndef SKIP_RUNTIME_CHECKS
    for (std::size_t i = 2; i < a.size(); ++i)
    {
        if (!::reinsirk::detail::ConcaveSteps(a[i - 2], a[i - 1], a[i]))
        {
            throw std::invalid_argument("min_plus_convolution_concave_arbitrary: first sequence is not concave");
        }
    }
#endif
    const auto amin = std::min(a.front(), a.back());
    const auto amax = *std::max_element(a.begin(), a.end());
    const auto bmin = *std::min_element(b.begin(), b.end());
    const auto bmax = *std::max_element(b.begin(), b.end());
    if (!::reinsirk::detail::ConcaveSumFits(amin, bmin) || !::reinsirk::detail::ConcaveSumFits(amax, bmax))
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
        ::reinsirk::detail::ConcaveRows<1> forward{a.data(), b.data() + j, out};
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
            ::reinsirk::detail::ConcaveRows<-1> reverse{a.data() + n - 1, b.data() + j + cols - 1,
                                                       result.data() + (j + n + cols - 2)};
            reverse.solve(cols - 1);
        }
    }
    return result;
}
#endif
