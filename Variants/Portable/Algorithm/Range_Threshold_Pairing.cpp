// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Range_Threshold_Pairing.cpp
// 参考（組数と必要な添字差）: https://atcoder.jp/contests/abc388/editorial/11904
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_threshold_pairing.md
//
// API一覧
// RangeThresholdPairing(first_partner): i と組める右側の添字が [first_partner[i],n) のときに使う。
// first_partner は非減少で i < first_partner[i] <= n。相手がなければ n。
// RangeThresholdPairing(values,can_pair): 同じ条件を満たす判定 can_pair(values[i],values[j]) から構築。
// n <= INT_MAX。判定を O(1) として構築は O(n+1) 時間・領域。入力の参照は保持しない。
// size(): 列の長さ。max_pairs(l,r): 半開区間 [l,r) で各添字を高々 1 回使う最大の組数 k。ともに O(1)。
// 整数幅は固定。照会で直接調べる差は unsigned のビット数の 2 倍以下。
// pairs(l,r): その k 組の添字を左側の昇順に返す。O(k+1) 時間・領域。0 <= l <= r <= size()。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <limits>
#include <ranges>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_THRESHOLD_PAIRING_DEFINED
#define SIRKIT_RANGE_THRESHOLD_PAIRING_DEFINED

class RangeThresholdPairing
{
    // 1 ブロックを unsigned のビット数と同じ長さにする。表の段数はこれを超えない。
    static constexpr int kBlock = std::numeric_limits<unsigned>::digits;
    std::vector<int> full_, gap_;
    std::vector<int> table_;
    int blocks_ = 0;
    int largest_ = 0;

    // [l,r) 内で min(最初の相手の添字,r)-i の最大値を求める。
    int max_gap(int l, int r) const
    {
        // 最初の相手がすべて r 未満の完全なブロックが right 個ある。
        // 次のブロックより後では、差は r-i なので最大値を更新しない。
        const int right = full_[r - 1];
        const int from = right * kBlock;
        const int left = l / kBlock;
        int answer = 0;
        if (from - l < kBlock)
        {
            const int last = std::min(kBlock, r - from);
            for (int i = l - from; i < last; ++i)
            {
                answer = std::max(answer, std::min(gap_[from + i], (r - from) - i));
            }
            return answer;
        }
        // 左端から 1 ブロック分を見る。中央の表と重なっても最大値は変わらない。
        answer = *std::max_element(gap_.begin() + l, gap_.begin() + l + kBlock);
        int boundary = 0;
        for (int i = 0; i < kBlock; ++i)
        {
            boundary = std::max(boundary, std::min(gap_[static_cast<std::size_t>(from) + i], (r - from) - i));
        }
        answer = std::max(answer, boundary);
        const int count = right - left - 1;
        if (count == 0)
        {
            return answer;
        }
        // 中央の完全なブロックを 2 のべき乗幅の区間 2 個で覆う。
        const int level = std::bit_width(static_cast<unsigned>(count)) - 1;
        const int row = level * blocks_;
        return std::max(answer, std::max(table_[row + left + 1], table_[row + right - (1 << level)]));
    }

    template <bool Direct>
    void build(auto length, auto partner)
    {
        if (length > std::numeric_limits<int>::max())
        {
            throw std::length_error("RangeThresholdPairing: input too long");
        }
        const int n = static_cast<int>(length);
        const auto size = static_cast<std::size_t>(n);
        full_.reserve(n);
        // 最後のブロックも同じ幅で読めるよう、末尾を 0 で埋める。
        gap_.resize((size + kBlock - 1) / kBlock * kBlock);
        int j = 0;
        for (int i = 0; i < n; ++i)
        {
            j = partner(i, j, n);
            gap_[i] = j - i;
            if constexpr (!Direct)
            {
                if (j == n)
                {
                    // 以降の左側にも相手がいない。添字から構築するときは末尾まで入力を検査する。
                    while (++i < n)
                    {
                        gap_[i] = n - i;
                    }
                    break;
                }
            }
        }
        // 各ブロックの末尾が初めて組める位置を境に、右端 r ごとの完全なブロック数を記録する。
        int start = 0;
        while (blocks_ < n / kBlock)
        {
            const int last = (blocks_ + 1) * kBlock - 1;
            const int threshold = last + gap_[last];
            full_.insert(full_.end(), threshold - start, blocks_);
            start = threshold;
            if (start == n)
            {
                break;
            }
            ++blocks_;
        }
        full_.insert(full_.end(), n - start, blocks_);
        // blocks_ <= n/kBlock かつ levels <= kBlock。表の要素数は n 以下。
        const int levels = std::bit_width(static_cast<unsigned>(blocks_));
        table_.resize(blocks_ * levels);
        for (int b = 0; b < blocks_; ++b)
        {
            table_[b] = *std::max_element(gap_.begin() + b * kBlock, gap_.begin() + (b + 1) * kBlock);
            largest_ = std::max(largest_, table_[b]);
        }
        if (n)
        {
            // 最初に相手がいなくなる位置を含むブロック。以後の差は n-i と減り続ける。
            const auto tail = gap_.begin() + blocks_ * kBlock;
            largest_ = std::max(largest_, *std::max_element(tail, tail + kBlock));
        }
        for (int level = 1; level < levels; ++level)
        {
            const int row = level * blocks_;
            const int previous = row - blocks_;
            const int half = 1 << (level - 1);
            for (int i = 0; i <= blocks_ - 2 * half; ++i)
            {
                table_[row + i] = std::max(table_[previous + i], table_[previous + i + half]);
            }
        }
    }

public:
    explicit RangeThresholdPairing(std::span<const int> first_partner)
    {
        build<true>(first_partner.size(), [&](int i, [[maybe_unused]] int previous, [[maybe_unused]] int n)
                    {
                        const int j = first_partner[i];
#ifndef SKIP_RUNTIME_CHECKS
                        if (j <= i || j > n || j < previous)
                        {
                            throw std::invalid_argument("RangeThresholdPairing: invalid first partner");
                        }
#endif
                        return j;
                    });
    }

    template <class Range, class Predicate>
        requires std::ranges::random_access_range<const Range> && std::ranges::sized_range<const Range>
    RangeThresholdPairing(const Range &values, Predicate can_pair)
    {
        const auto a = std::ranges::begin(values);
        build<false>(std::ranges::size(values), [&](int i, int previous, int n)
                     {
                         int j = std::max(previous, i + 1);
                         while (j < n && !can_pair(a[i], a[j]))
                         {
                             ++j;
                         }
                         return j;
                     });
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(full_.size());
    }

    [[nodiscard]] int max_pairs(int l, int r) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (l < 0 || l > r || r > size())
        {
            throw std::out_of_range("RangeThresholdPairing: invalid interval");
        }
#endif
        const int width = r - l;
        // 必要な差がどこでも十分小さければ、区間の長さを 2 で割った組数を作れる。
        if (width < 2 || largest_ <= width - width / 2)
        {
            return width / 2;
        }
        if (gap_[l] >= width)
        {
            return 0;
        }
        // 両端から k 個ずつ選ぶと対応する添字の差は width-k になる。
        return std::min(width / 2, width - max_gap(l, r));
    }

    [[nodiscard]] std::vector<std::pair<int, int>> pairs(int l, int r) const
    {
        const int count = max_pairs(l, r);
        std::vector<std::pair<int, int>> result(count);
        for (int i = 0; i < count; ++i)
        {
            result[i] = {l + i, r - count + i};
        }
        return result;
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
