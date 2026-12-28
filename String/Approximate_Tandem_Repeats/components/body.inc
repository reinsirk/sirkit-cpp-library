#include <algorithm>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <vector>

#ifndef SIRKIT_APPROXIMATE_TANDEM_REPEATS_DEFINED
#define SIRKIT_APPROXIMATE_TANDEM_REPEATS_DEFINED

namespace detail
{
// 2接尾辞の間に並ぶ隣接LCPの最小値が、求める共通接頭辞長になる。
class TandemLcp
{
    std::vector<int> ranks_;
    StaticRangeMinimum<int> lcp_;

    static std::vector<int> prepare(const std::vector<int> &symbols, int upper, std::vector<int> &ranks)
    {
        const auto suffixes = build_suffix_array(symbols, upper);
        for (int i = 0; i < static_cast<int>(symbols.size()); ++i)
        {
            ranks[suffixes[i]] = i;
        }
        return build_lcp_array(symbols, suffixes);
    }

  public:
    TandemLcp(const std::vector<int> &symbols, int upper) : ranks_(symbols.size()), lcp_(prepare(symbols, upper, ranks_))
    {
    }

    int common(int a, int b) const
    {
        const int left = std::min(ranks_[a], ranks_[b]);
        const int right = std::max(ranks_[a], ranks_[b]);
        return lcp_.min(left, right);
    }
};

template <class Sequence>
class TandemQueries
{
    const Sequence &values_;
    int n_;
    int budget_;
    int step_ = 0;
    std::vector<int> before_, after_;
    std::optional<TandemLcp> forward_, backward_;

    // < の同値類で整数に圧縮し、正順と逆順の索引を同じ番号で作る。
    void build()
    {
        std::vector<int> symbols(n_);
        int upper = 0;
        {
            std::vector<int> order(n_);
            std::iota(order.begin(), order.end(), 0);
            const auto less = [&](int a, int b) -> bool { return values_[a] < values_[b]; };
            std::sort(order.begin(), order.end(), less);
            for (int i = 1; i < n_; ++i)
            {
                upper += less(order[i - 1], order[i]);
                symbols[order[i]] = upper;
            }
        }
        forward_.emplace(symbols, upper);
        std::reverse(symbols.begin(), symbols.end());
        backward_.emplace(symbols, upper);
    }

  public:
    TandemQueries(const Sequence &values, int n) : values_(values), n_(n), budget_(n / 2) {}

    bool different(int a, int b) const
    {
        const auto &x = values_[a];
        const auto &y = values_[b];
        return bool(x < y) || bool(y < x);
    }

    // 間隔stepで比べたとき、各位置から前後に何回一致が続くかを記録する。
    void runs(int step)
    {
        step_ = step;
        before_.resize(n_);
        after_.resize(n_);
        for (int i = 0; i < n_ - step; ++i)
        {
            if (!different(i, i + step))
            {
                before_[i + step] = before_[i + step - 1] + 1;
            }
        }
        for (int i = n_ - step - 1; i >= 0; --i)
        {
            if (!different(i, i + step))
            {
                after_[i] = after_[i + 1] + 1;
            }
        }
    }

    // start と start+period から direction の向きに比較し、limit 個までの一致長を返す。
    int common(int direction, int start, int period, int limit)
    {
        if (limit == 0 || different(start, start + period))
        {
            return 0;
        }
        if (!forward_)
        {
            if (after_.empty())
            {
                // 32個を超える直接比較の合計を列長の半分までに抑える。
                const int cap = std::min(limit, 32 + budget_);
                int len = 1;
                while (len < cap && !different(start + direction * len, start + period + direction * len))
                {
                    ++len;
                }
                budget_ -= std::max(0, len - 32);
                if (len < cap || cap == limit)
                {
                    return len;
                }
            }
            else
            {
                // 最初のstep_個が一致すれば、両区間で同じ周期が続く間も一致する。
                // 先に一方だけ周期が崩れると、そこで不一致になる。
                const auto &lengths = direction == 1 ? after_ : before_;
                int len = 0;
                for (int i = 0; i < 32; ++i)
                {
                    const int pos = start + direction * len;
                    for (int j = 0; j < step_; ++j)
                    {
                        if (len == limit || different(start + direction * len, start + period + direction * len))
                        {
                            return len;
                        }
                        ++len;
                    }
                    const int a = lengths[pos], b = lengths[pos + period];
                    len += std::min(a, b);
                    if (a != b || len >= limit)
                    {
                        return std::min(len, limit);
                    }
                }
            }
            // 直接求める上限に達したら、以後はすべての照会に索引を使う。
            build();
        }
        if (direction == 1)
        {
            return std::min(limit, forward_->common(start, start + period));
        }
        else
        {
            return std::min(limit, backward_->common(n_ - 1 - start - period, n_ - 1 - start));
        }
    }

    // 先頭からの正確な一致長が安く分かるときだけ使う。分からなければ0を返す。
    int same_prefix(int start, int d) const
    {
        if (forward_)
        {
            return forward_->common(start, start + d);
        }
        if (after_.empty())
        {
            return 0;
        }
        const int x = after_[start], y = after_[start + d];
        if (x == y)
        {
            return 0;
        }
        for (int i = 0; i < step_; ++i)
        {
            if (different(start + i, start + d + i))
            {
                return 0;
            }
        }
        return step_ + std::min(x, y);
    }

    // out[j] は不一致が j 個に達する最小の長さ。k+1 個未満で終われば番兵を置く。
    int cuts(int direction, int start, int period, int limit, int k, std::vector<int> &out)
    {
        out[0] = 0;
        int count = 0;
        int length = 0;
        while (length < limit)
        {
            const int same = common(direction, start + length * direction, period, limit - length);
            if (same == limit - length)
            {
                break;
            }
            length += same + 1;
            out[++count] = length;
            if (count > k)
            {
                return k;
            }
        }
        out[count + 1] = limit + 1;
        return count;
    }
};
} // namespace detail

template <class Sequence>
    requires requires(const Sequence &s, std::size_t i) {
        { s.size() } -> std::convertible_to<std::size_t>;
        { s[i] < s[i] } -> std::convertible_to<bool>;
    }
[[nodiscard]] std::vector<int> adjacent_repeat_counts_by_period(const Sequence &sequence, int k = 0)
{
    const std::size_t size = sequence.size();
    detail::suffix_length_check(size);
#ifndef SKIP_RUNTIME_CHECKS
    if (k < 0)
    {
        throw std::invalid_argument("adjacent_repeat_counts_by_period: negative mismatch count");
    }
#endif
    const int n = static_cast<int>(size);
    std::vector<int> answer(n / 2 + 1);
    if (n < 2 || static_cast<unsigned>(k) > static_cast<unsigned>(n / 2))
    {
        return answer;
    }

    detail::TandemQueries<Sequence> queries(sequence, n);
    // 短い周期から外れる位置が少なければ、その周期を一致長の計算に使う。
    int step = 0;
    if (n > 64)
    {
        for (int p = 1; p <= 8; ++p)
        {
            int changes = 0;
            for (int i = p; i < n && changes <= n / 16; ++i)
            {
                changes += queries.different(i - p, i);
            }
            if (p == 1 && changes == 0)
            {
                if (k == 0)
                {
                    for (int d = 1; d <= n / 2; ++d)
                    {
                        answer[d] = n - 2 * d + 1;
                    }
                }
                return answer;
            }
            if (changes <= n / 16)
            {
                step = p;
                break;
            }
        }
    }
    // 短い区間や、列長に比べてkが大きいときは、窓を1つずつ動かす。
    const int direct = n <= 64 || (step == 0 && k >= n / 32) ? n / 2 : std::max(8, k);
    for (int d = std::max(1, k); d <= direct; ++d)
    {
        int distance = 0;
        for (int i = 0; i < d; ++i)
        {
            distance += queries.different(i, i + d);
        }
        int count = distance == k;
        for (int i = 0; i < n - 2 * d; ++i)
        {
            distance += queries.different(i + d, i + 2 * d) - queries.different(i, i + d);
            count += distance == k;
        }
        answer[d] = count;
    }
    if (direct == n / 2)
    {
        return answer;
    }
    if (step != 0)
    {
        queries.runs(step);
    }
    // 2つ先との大小関係を64個までまとめる。1か所の不一致で変わるビットは高々2個。
    std::vector<std::uint64_t> trend;
    if (k < 16 && step == 0)
    {
        trend.resize(n);
        for (int i = n - 3; i >= 0; --i)
        {
            trend[i] = (trend[i + 1] << 1) | bool(sequence[i] < sequence[i + 2]);
        }
    }
    const auto too_many = [k](std::uint64_t diff)
    {
        if (k == 1)
        {
            diff &= diff - 1;
            diff &= diff - 1;
            return diff != 0;
        }
        return k == 0 ? diff != 0 : std::popcount(diff) > 2 * k;
    };
    std::vector<int> left(k + 2), right(k + 2);
    for (int d = direct + 1; d <= n / 2; ++d)
    {
        const int width = std::min(64, (d - 1) / 2 - 1);
        const auto mask = ~std::uint64_t{0} >> (64 - width);
        int start = 0;
        while (start <= n - 2 * d)
        {
            // [start,border) から始まる全候補が、位置 border-1 の比較を含む。
            const int border = start + d;
            if (!trend.empty())
            {
                // 左右のどちらかの幅 width+2 の区間が必ず候補に収まる。
                const int center = border - 1;
                const auto a = (trend[center - width - 1] ^ trend[center + d - width - 1]) & mask;
                const auto b = (trend[center] ^ trend[center + d]) & mask;
                if (too_many(a) && too_many(b))
                {
                    start = border;
                    continue;
                }
            }
            const int need = k - queries.different(border - 1, border - 1 + d);
            if (need == k)
            {
                const int run = queries.same_prefix(start, d);
                if (run >= d)
                {
                    if (k == 0)
                    {
                        answer[d] += run - d + 1;
                    }
                    // 次の候補の border-1 は不一致になるので、次回は通常どおりd進む。
                    start += run - d + 1;
                    continue;
                }
            }
            start = border;
            if (need < 0)
            {
                continue;
            }
            // 中央の1か所を除き、左にx個、右にd-1-x個を選ぶ。
            const int limit = std::min(d - 1, n - d - border);
            if (need == 0)
            {
                const int a = queries.common(-1, border - 2, d, d - 1);
                const int b = queries.common(1, border, d, limit);
                answer[d] += std::max(0, a + b - d + 2);
                continue;
            }
            const int a = queries.cuts(-1, border - 2, d, d - 1, need, left);
            const int b = queries.cuts(1, border, d, limit, need, right);
            // 左にj個、右にneed-j個の不一致があるxの範囲を交差させる。
            for (int j = std::max(0, need - b); j <= a; ++j)
            {
                const int first = std::max(left[j], d - right[need - j + 1]);
                const int last = std::min(left[j + 1], d - right[need - j]);
                answer[d] += std::max(0, last - first);
            }
        }
    }
    return answer;
}

[[nodiscard]] inline std::vector<int> adjacent_repeat_counts_by_period(std::string_view text, int k = 0)
{
    return adjacent_repeat_counts_by_period<std::string_view>(text, k);
}

#endif
