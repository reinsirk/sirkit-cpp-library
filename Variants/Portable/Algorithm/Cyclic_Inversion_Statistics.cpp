// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Cyclic_Inversion_Statistics.cpp
// 参考（単調な区間の利用）: https://doi.org/10.4230/LIPIcs.ESA.2018.4
// 参考（巡回シフトの転倒数の差分）: https://atcoder.jp/contests/arc218/editorial/19876
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/cyclic_inversion_statistics.md
//
// API一覧
// CyclicInversionStatistics(values,less={}): 長さnの列から構築。O(1+n log(r+1))時間・O(n+1)領域。
// rは左から順に非減少または狭義減少の区間を最大限に延ばして分割したときの区間数。
// valuesは長さが分かるランダムアクセス範囲。lessは既定でstd::less<>。同値の組は転倒に含まない。
// inversion_count(): 現在の転倒数。rotation_inversion_sum(): 全n個の左巡回シフトの転倒数の和。各O(1)。
// left_rotation_counts(): 0回からn-1回の左巡回シフトの転倒数を順に返す。O(n+1)時間・領域。
// swap_adjacent(i): 0始まりの位置iとi+1を交換。O(1)。末尾と先頭の交換は扱わない。
// size()/empty(): 長さ/空か。O(1)。集計値はint64_t。n<=2642246、空構築可、ムーブ元は空。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <numeric>
#include <ranges>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_CYCLIC_INVERSION_STATISTICS_DEFINED
#define SIRKIT_CYCLIC_INVERSION_STATISTICS_DEFINED

namespace detail
{
inline constexpr int kMaxCyclicInversionLength = 2'642'246;

inline void check_cyclic_inversion_length(auto n)
{
    // n個の転倒数をすべて足した上限 n*n*(n-1)/2 が int64_t に収まる。
    if (n > kMaxCyclicInversionLength)
    {
        throw std::length_error("CyclicInversionStatistics: input too long");
    }
}
} // namespace detail

class CyclicInversionStatistics
{
    std::vector<int> rotation_changes_;
    std::int64_t inversions_ = 0;
    std::int64_t rotation_sum_ = 0;

    // 異なる値が少なければ、値の代表位置だけを整列して添字のマージを省く。
    int count_prefix(int n, std::vector<int> &positions, const auto &less)
    {
        constexpr int kLimit = 512;
        const int budget = std::min(kLimit, n / 128);
        struct Key
        {
            int index, id;
        };
        std::array<Key, kLimit> order;
        // id は発見順、order は比較順。代表位置の挿入後も既存の id は変わらない。
        int used = 0;
        int length = 0;
        for (; length < n; ++length)
        {
            const int i = length;
            // 挿入位置の候補は [0,used]。前半が短い奇数幅でも長い方の幅にそろえて進める。
            int lo = 0;
            for (int span = used + 1; span > 1; span -= span / 2)
            {
                const int step = span / 2;
                lo += less(order[lo + step - 1].index, i) ? step : 0;
            }
            if (lo == used || less(i, order[lo].index))
            {
                if (used == budget)
                {
                    break;
                }
                std::move_backward(order.begin() + lo, order.begin() + used, order.begin() + used + 1);
                order[lo] = {i, used++};
            }
            rotation_changes_[i] = order[lo].id;
        }
        if (length < n / 16)
        {
            return 0;
        }
        // ここからは順位を固定できる。既出の頻度を小さな Fenwick 木で数える。
        std::array<int, kLimit> keys;
        for (int i = 0; i < used; ++i)
        {
            keys[order[i].id] = i;
        }
        std::array<int, kLimit> delta{};
        std::array<int, kLimit + 1> tree{};
        for (int i = 0; i < length; ++i)
        {
            const int key = keys[rotation_changes_[i]];
            ++delta[key];
            int larger = i;
            for (int j = key + 1; j > 0; j &= j - 1)
            {
                larger -= tree[j];
            }
            inversions_ += larger;
            for (int j = key + 1; j <= used; j += j & -j)
            {
                ++tree[j];
            }
        }
        int begin = 0;
        for (int i = 0; i < used; ++i)
        {
            const int end = begin + delta[i];
            delta[i] = length == n ? n - begin - end : begin;
            begin = end;
        }
        if (length == n)
        {
            for (auto &x : rotation_changes_)
            {
                x = delta[keys[x]];
            }
        }
        else
        {
            // 末尾近くで上限を超えても、計数済みの先頭部分を整列済みの一区間として使う。
            positions.resize(n);
            for (int i = 0; i < length; ++i)
            {
                positions[delta[keys[rotation_changes_[i]]]++] = i;
            }
        }
        return length;
    }

    // 連続した区間を隣同士で併合する。入力そのものは動かさず、添字だけを並べる。
    static std::int64_t order_and_count(int prefix, std::vector<int> &order, std::vector<int> &work, const auto &less)
    {
        const int n = static_cast<int>(order.size());
        std::int64_t total = 0;
        std::vector<int> ends;
        constexpr int kMinRun = 24;
        ends.reserve((order.size() + kMinRun - 1) / kMinRun);
        if (prefix > 0)
        {
            ends.push_back(prefix);
        }
        for (int start = prefix; start < n;)
        {
            int end = start + 1;
            if (end < n && less(end, start))
            {
                ++end;
                while (end < n && less(end, end - 1))
                {
                    ++end;
                }
                const std::int64_t length = end - start;
                total += length * (length - 1) / 2;
                std::reverse(order.begin() + start, order.begin() + end);
            }
            else
            {
                while (end < n && !less(end, end - 1))
                {
                    ++end;
                }
            }
            // 短い区間だけ挿入で伸ばし、マージの初期段数を減らす。
            while (end < n && end - start < kMinRun)
            {
                int dest = end;
                while (dest > start && less(end, order[dest - 1]))
                {
                    order[dest] = order[dest - 1];
                    --dest;
                }
                order[dest] = end;
                total += end - dest;
                ++end;
            }
            ends.push_back(end);
            start = end;
        }

        while (ends.size() > 1)
        {
            int start = 0;
            std::size_t next = 0;
            for (std::size_t pair = 0; pair < ends.size(); pair += 2)
            {
                const int middle = ends[pair];
                const int end = pair + 1 < ends.size() ? ends[pair + 1] : middle;
                int i = start;
                int j = middle;
                int dest = start;
                while (i < middle && j < end)
                {
                    // 同値なら左を先に取る。右を取るときだけ、左の残りすべてと転倒する。
                    if (less(order[j], order[i]))
                    {
                        total += middle - i;
                        work[dest++] = order[j++];
                    }
                    else
                    {
                        work[dest++] = order[i++];
                    }
                }
                auto out = std::copy(order.begin() + i, order.begin() + middle, work.begin() + dest);
                std::copy(order.begin() + j, order.begin() + end, out);
                ends[next++] = end;
                start = end;
            }
            ends.resize(next);
            order.swap(work);
        }
        return total;
    }

    template <class Visitor>
    void visit_left_rotations(Visitor visit) const
    {
        auto current = inversions_;
        for (const auto change : rotation_changes_)
        {
            visit(current);
            current += change;
        }
    }

public:
    CyclicInversionStatistics() = default;

    template <class Range, class Compare = std::less<>>
        requires std::ranges::random_access_range<const Range> && std::ranges::sized_range<const Range> && std::indirect_strict_weak_order<Compare, std::ranges::iterator_t<const Range>>
    explicit CyclicInversionStatistics(const Range &values, Compare less = {})
    {
        const auto length = std::ranges::size(values);
        detail::check_cyclic_inversion_length(length);
        const auto count = static_cast<std::size_t>(length);
        const int n = static_cast<int>(count);
        rotation_changes_.resize(count);
        const auto first = std::ranges::begin(values);
        const auto position_less = [&](int a, int b)
        {
            return std::invoke(less, first[a], first[b]);
        };
        std::vector<int> positions;
        const int prefix = n < 256 ? 0 : count_prefix(n, positions, position_less);
        if (prefix < n)
        {
            positions.resize(count);
            std::iota(positions.begin() + prefix, positions.end(), prefix);
            inversions_ += order_and_count(prefix, positions, rotation_changes_, position_less);
            for (std::size_t begin = 0; begin < count;)
            {
                std::size_t end = begin + 1;
                while (end < count && !position_less(positions[begin], positions[end]))
                {
                    ++end;
                }
                // 先頭の値を末尾へ移すと、より大きい値との組が増え、より小さい値との組が減る。
                const int change = n - static_cast<int>(end) - static_cast<int>(begin);
                for (std::size_t i = begin; i < end; ++i)
                {
                    rotation_changes_[static_cast<std::size_t>(positions[i])] = change;
                }
                begin = end;
            }
        }
        visit_left_rotations([&](std::int64_t value)
                             {
                                 rotation_sum_ += value;
                             });
    }

    CyclicInversionStatistics(const CyclicInversionStatistics &) = default;

    CyclicInversionStatistics(CyclicInversionStatistics &&other) noexcept
        : rotation_changes_(std::move(other.rotation_changes_)),
          inversions_(std::exchange(other.inversions_, 0)), rotation_sum_(std::exchange(other.rotation_sum_, 0))
    {
        other.rotation_changes_.clear();
    }

    CyclicInversionStatistics &operator=(CyclicInversionStatistics other) noexcept
    {
        rotation_changes_.swap(other.rotation_changes_);
        std::swap(inversions_, other.inversions_);
        std::swap(rotation_sum_, other.rotation_sum_);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return rotation_changes_.size();
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return rotation_changes_.empty();
    }

    [[nodiscard]] std::int64_t inversion_count() const noexcept
    {
        return inversions_;
    }

    [[nodiscard]] std::int64_t rotation_inversion_sum() const noexcept
    {
        return rotation_sum_;
    }

    [[nodiscard]] std::vector<std::int64_t> left_rotation_counts() const
    {
        std::vector<std::int64_t> result;
        result.reserve(size());
        visit_left_rotations([&](std::int64_t value)
                             {
                                 result.push_back(value);
                             });
        return result;
    }

    // 値が大きいほど差分は厳密に小さいので、差分だけで大小と同値を判定できる。
    // 隣り合う二つの回転差分の重みは1だけ異なる。
    void swap_adjacent(std::size_t position)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (position >= size() || position + 1 >= size())
        {
            throw std::out_of_range("CyclicInversionStatistics: adjacent positions");
        }
#endif
        const auto first = rotation_changes_[position];
        const auto second = rotation_changes_[position + 1];
        const int difference = (first > second) - (first < second);
        inversions_ += difference;
        rotation_sum_ += static_cast<std::int64_t>(size()) * difference + second - first;
        std::swap(rotation_changes_[position], rotation_changes_[position + 1]);
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
