#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://judge.yosupo.jp/problem/static_range_mode_query

// Library: DataStructure/Static_Range_Mode.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: DataStructure/Static_Range_Mode.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/static_range_mode.md
//
// 参考（頻度の初到達位置）: https://github.com/iwiwi/algorithm-proofs/tree/main/09-Faster-range-mode-queries-in-linear-space
// API一覧
// StaticRangeMode: std::vectorを渡して要素型を推論できる。
// StaticRangeMode<T>(values): 長さnの静的な列を前計算する。O(1+n√n)時間・O(n+1)領域。
// query(l,r): 半開区間[l,r)の最頻値1つと出現回数のpairを返す。空区間はnullopt。O(√n+1)。
// size(): 要素数を返す。O(1)。添字は0始まり、n<=INT_MAX。Tは全順序付きでコピー可能。
// 前計算後は、照会の一覧を用意せず1件ずつ答えられる。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_STATIC_RANGE_MODE_DEFINED
#define SIRKIT_STATIC_RANGE_MODE_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline void CheckStaticRangeModeSize(std::size_t size)
{
    if (size > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("StaticRangeMode: too many values");
    }
}
}

template <std::totally_ordered T = std::int64_t>
    requires std::copyable<T>
class StaticRangeMode
{
public:
    explicit StaticRangeMode(std::span<const T> input = {})
    {
        /*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckStaticRangeModeSize(input.size());
        if (input.empty())
        {
            return;
        }

        ids_.resize(input.size());
        alphabet_.reserve(input.size());
        std::vector<int> offsets;
        const bool ordered = std::is_sorted(input.begin(), input.end()) || std::is_sorted(input.rbegin(), input.rend());
        if (ordered)
        {
            offsets.reserve(input.size() + 1);
            offsets.push_back(0);
            alphabet_.push_back(input.front());
            for (std::size_t i = 1; i < input.size(); ++i)
            {
                if (input[i] != alphabet_.back())
                {
                    offsets.push_back(static_cast<int>(i));
                    alphabet_.push_back(input[i]);
                }
                ids_[i] = static_cast<int>(alphabet_.size()) - 1;
            }
            offsets.push_back(size());
        }
        else if constexpr (std::integral<T> && sizeof(T) <= 4)
        {
            CompressIntegers(input);
        }
        else
        {
            alphabet_.assign(input.begin(), input.end());
            std::sort(alphabet_.begin(), alphabet_.end());
            alphabet_.erase(std::unique(alphabet_.begin(), alphabet_.end()), alphabet_.end());
            for (std::size_t i = 0; i < input.size(); ++i)
            {
                ids_[i] = static_cast<int>(std::lower_bound(alphabet_.begin(), alphabet_.end(), input[i])
                                           - alphabet_.begin());
            }
        }
        if (alphabet_.size() == 1)
        {
            return;
        }
        if (alphabet_.size() == 2)
        {
            prefix_.resize(input.size() + 1);
            for (std::size_t i = 0; i < input.size(); ++i)
            {
                prefix_[i + 1] = prefix_[i] + ids_[i];
            }
            return;
        }
        if (ordered)
        {
            BuildRuns(std::move(offsets));
            return;
        }
        {
            offsets.resize(alphabet_.size() + 1);
            for (int id : ids_)
            {
                ++offsets[id + 1];
            }
            max_count_ = *std::max_element(offsets.begin(), offsets.end());
            if (UseDenseIndex())
            {
                BuildDenseIndex();
                return;
            }
            std::partial_sum(offsets.begin(), offsets.end(), offsets.begin());
        }
        if (max_count_ == 1)
        {
            return;
        }
        positions_.resize(input.size());
        occurrences_.reserve(input.size());
        {
            auto next = offsets;
            for (int i = 0; i < size(); ++i)
            {
                const auto id = ids_[i];
                const auto rank = next[id]++;
                occurrences_.push_back({rank, rank - offsets[id], offsets[id + 1] - rank - 1});
                positions_[rank] = i;
            }
        }
        BuildIndex(offsets);
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(ids_.size());
    }

    [[nodiscard]] std::optional<std::pair<T, int>> query(int left, int right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left < 0 || left > right || right > size())
        {
            throw std::out_of_range("StaticRangeMode: invalid range");
        }
#endif
        if (left == right)
        {
            return std::nullopt;
        }

        if (width_ == 0)
        {
            return QuerySpecial(left, right);
        }
        Candidate best{};
        int left_end = right;
        int right_begin = right;
        // 短い区間では頻出値を列挙するより、出現位置を直接調べる。
        if (right - left > std::max(2 * width_, static_cast<int>(heavy_.size())))
        {
            const int first = (left >> shift_) + ((left & (width_ - 1)) != 0);
            left_end = first * width_;
            if (full_[left] < right)
            {
                return std::pair<T, int>{alphabet_[ids_[full_[left]]], max_count_};
            }
            // 初到達表は右端の端数も含む。上限に達した場合だけ境界間の個数に戻す。
            if (!rises_.empty())
            {
                const int *row = rises_.data() + static_cast<std::size_t>(first) * cap_;
                if (row[cap_ - 1] >= right)
                {
                    // 全て異なる場合と、上限の直前まで達した場合は探索不要。
                    int count = 1;
                    if (row[1] < right)
                    {
                        count = cap_ - 1;
                        if (row[count - 1] >= right)
                        {
                            count = static_cast<int>(std::lower_bound(row + 2, row + count - 1, right) - row);
                        }
                    }
                    best = {ids_[row[count - 1]], count};
                    if (count == max_count_ - 1)
                    {
                        return std::pair<T, int>{alphabet_[best.id], count};
                    }
                }
            }
            if (best.count == 0)
            {
                // 上限に達する値が1種類なら、その区間内の個数だけで確定する。
                if (heavy_.size() == 1)
                {
                    return std::pair<T, int>{alphabet_[heavy_.front()], prefix_[right] - prefix_[left]};
                }
                // 境界以降の最頻値は頻出値。右端の端数を除くと勝者が変わり得るため、
                // 頻出値の境界間の最大回数を下限にして、端数も後で数える。
                const int last = right >> shift_;
                right_begin = last * width_;
                best = FrequentMode(first, last);
            }
        }
        else
        {
            best = {ids_[left], 1};
        }

        // 左端の候補は右へ、右端の候補は左へ数える。
        // bestより1回多く出るかだけを調べ、見つかった分だけしきい値を上げる。
        for (int i = left; i < left_end; ++i)
        {
            const auto &occurrence = occurrences_[i];
            while (best.count <= occurrence.after && positions_[occurrence.rank + best.count] < right)
            {
                best = {ids_[i], best.count + 1};
            }
        }
        for (int i = right; i > right_begin;)
        {
            --i;
            const auto &occurrence = occurrences_[i];
            while (best.count <= occurrence.before && positions_[occurrence.rank - best.count] >= left)
            {
                best = {ids_[i], best.count + 1};
            }
        }
        return std::pair<T, int>{alphabet_[best.id], best.count};
    }

private:
    struct Candidate
    {
        int id = 0, count = 0;
    };

    struct Occurrence
    {
        // positions_上の添字と、同じ値がこの位置より前・後に出る回数。
        int rank, before, after;
    };

    std::vector<T> alphabet_;
    std::vector<Occurrence> occurrences_;
    std::vector<int> ids_, positions_;
    std::vector<int> full_, rises_, heavy_, prefix_;
    int max_count_ = 0, shift_ = 0, width_ = 0, cap_ = 0;

    [[nodiscard]] Candidate FrequentMode(int first, int last) const
    {
        const auto a = first * heavy_.size(), b = last * heavy_.size();
        // 個数と頻出値の添字が16ビットずつに収まれば1回の走査で決める。
        if (std::max<std::size_t>(max_count_, heavy_.size()) <= 65535)
        {
            std::uint32_t score = 0;
            for (std::size_t i = 0; i < heavy_.size(); ++i)
            {
                const auto count = static_cast<std::uint32_t>(prefix_[b + i] - prefix_[a + i]);
                score = std::max(score, (count << 16) | static_cast<std::uint32_t>(i));
            }
            return {heavy_[score & 65535], static_cast<int>(score >> 16)};
        }
        else
        {
            // 回数だけを先に求め、最大値の計算をベクトル化できるようにする。
            int peak = 0;
            for (std::size_t i = 0; i < heavy_.size(); ++i)
            {
                peak = std::max(peak, prefix_[b + i] - prefix_[a + i]);
            }
            std::size_t winner = 0;
            while (prefix_[b + winner] - prefix_[a + winner] != peak)
            {
                ++winner;
            }
            return {heavy_[winner], peak};
        }
    }

    [[nodiscard]] std::pair<T, int> QuerySpecial(int left, int right) const
    {
        if (alphabet_.size() <= 2)
        {
            if (alphabet_.size() == 1)
            {
                return std::pair<T, int>{alphabet_.front(), right - left};
            }
            const int ones = prefix_[right] - prefix_[left];
            const int zeros = right - left - ones;
            return std::pair<T, int>{alphabet_[ones > zeros], std::max(ones, zeros)};
        }
        if (max_count_ == 1 || right - left == 1)
        {
            return {alphabet_[ids_[left]], 1};
        }
        if (!runs_.empty())
        {
            return QueryRuns(left, right);
        }
        const auto best = DenseMode(left, right);
        return {alphabet_[best.id], best.count};
    }

    // 単調な列では、区間の両端を除く連続部分の長さを比較すればよい。
    std::vector<int> runs_, next_max_;
    int first_repeat_ = 0, last_repeat_ = 0;
    std::vector<Candidate> tree_;

    void BuildRuns(std::vector<int> offsets)
    {
        const auto n = alphabet_.size();
        if (n == ids_.size())
        {
            max_count_ = 1;
            return;
        }
        runs_ = std::move(offsets);
        tree_.resize(2 * n);
        for (std::size_t i = 0; i < n; ++i)
        {
            tree_[n + i] = {static_cast<int>(i), runs_[i + 1] - runs_[i]};
        }
        for (std::size_t i = n - 1; i > 0; --i)
        {
            tree_[i] = Longer(tree_[2 * i], tree_[2 * i + 1]);
        }
        max_count_ = tree_[1].count;
        last_repeat_ = static_cast<int>(n) - 1;
        while (tree_[n + first_repeat_].count == 1)
        {
            ++first_repeat_;
        }
        while (tree_[n + last_repeat_].count == 1)
        {
            --last_repeat_;
        }
        // 単発の値だけの両端には最多の連続部分がない。中央だけを逆順に調べる。
        int next = static_cast<int>(n);
        next_max_.resize(n + 1, next);
        for (int i = last_repeat_; i >= first_repeat_; --i)
        {
            if (tree_[n + i].count == max_count_)
            {
                next = i;
            }
            next_max_[i] = next;
        }
        std::fill_n(next_max_.begin(), first_repeat_, next);
    }

    static Candidate Longer(Candidate a, Candidate b)
    {
        return a.count < b.count ? b : a;
    }

    [[nodiscard]] std::pair<T, int> QueryRuns(int left, int right) const
    {
        const int a = ids_[left], b = ids_[right - 1];
        if (a == b)
        {
            return {alphabet_[a], right - left};
        }
        if (b < first_repeat_ || a > last_repeat_)
        {
            return {alphabet_[a], 1};
        }
        const int peak = next_max_[a + 1];
        if (peak < b)
        {
            return {alphabet_[peak], max_count_};
        }
        Candidate best = Longer({a, runs_[a + 1] - left}, {b, right - runs_[b]});
        std::size_t l = alphabet_.size() + a + 1, r = alphabet_.size() + b;
        while (l < r)
        {
            if (l & 1)
            {
                best = Longer(best, tree_[l++]);
            }
            if (r & 1)
            {
                best = Longer(best, tree_[--r]);
            }
            l >>= 1;
            r >>= 1;
        }
        return {alphabet_[best.id], best.count};
    }

    // 整数の種類が少ないときは小さな表だけで圧縮する。
    // 衝突が続いた場合も最悪計算量を保つため、基数ソートに切り替える。
    void CompressIntegers(std::span<const T> input)
        requires (std::integral<T> && sizeof(T) <= 4)
    {
        std::array<int, 2048> slots{};
        for (std::size_t i = 0; i < input.size(); ++i)
        {
            unsigned slot = (static_cast<std::uint32_t>(input[i]) * 2654435769u) >> 21;
            int probes = 0;
            while (slots[slot] && alphabet_[slots[slot] - 1] != input[i])
            {
                if (++probes == 16)
                {
                    CompressByDigits(input);
                    return;
                }
                slot = (slot + 1) & 2047;
            }
            if (!slots[slot])
            {
                alphabet_.push_back(input[i]);
                slots[slot] = static_cast<int>(alphabet_.size());
            }
            ids_[i] = slots[slot] - 1;
        }
    }

    // 同値な位置が連続すればよいので、負の値も符号なしのビット列で並べる。
    void CompressByDigits(std::span<const T> input)
        requires (std::integral<T> && sizeof(T) <= 4)
    {
        std::vector<int> order(size()), scratch(size());
        std::iota(order.begin(), order.end(), 0);
        for (int shift = 0; shift < 32; shift += 11)
        {
            const auto digit = [shift](T value)
            {
                return (static_cast<std::uint32_t>(value) >> shift) & 2047u;
            };
            std::array<int, 2049> starts{};
            for (T value : input)
            {
                ++starts[digit(value) + 1];
            }
            std::partial_sum(starts.begin(), starts.end(), starts.begin());
            for (int i : order)
            {
                scratch[starts[digit(input[i])]++] = i;
            }
            order.swap(scratch);
        }
        alphabet_.clear();
        alphabet_.push_back(input[order.front()]);
        for (int i : order)
        {
            if (input[i] != alphabet_.back())
            {
                alphabet_.push_back(input[i]);
            }
            ids_[i] = static_cast<int>(alphabet_.size()) - 1;
        }
    }

    static constexpr int kDenseLimit = 512;
    static constexpr int kDenseWidth = 32;
    int stride_ = 0;
    std::vector<std::uint16_t> dense_;

    [[nodiscard]] int BlockShift() const
    {
        const int bits = std::bit_width(static_cast<unsigned>(size()));
        return std::max(0, (bits - 3) / 2);
    }

    bool UseDenseIndex() const
    {
        if (alphabet_.size() > kDenseLimit || max_count_ > std::numeric_limits<std::uint16_t>::max())
        {
            return false;
        }
        // 出現回数が少ないときは初到達表で候補を絞る。
        const int threshold = 2 << BlockShift();
        const int average = size() / static_cast<int>(alphabet_.size());
        if (average < threshold * 3 / 4 || max_count_ <= threshold + 1)
        {
            return false;
        }
        if (average >= 2 * threshold)
        {
            return true;
        }
        int changes = 0;
        for (int i = 1; i < size(); ++i)
        {
            changes += ids_[i] != ids_[i - 1];
        }
        return changes > size() / 16;
    }

    void BuildDenseIndex()
    {
        stride_ = (static_cast<int>(alphabet_.size()) + 15) & ~15;
        dense_.resize(static_cast<std::size_t>(size() / kDenseWidth + 1) * stride_);
        auto *row = dense_.data();
        for (int i = 0; i <= size() - kDenseWidth; i += kDenseWidth)
        {
            std::copy_n(row, stride_, row + stride_);
            row += stride_;
            for (int j = i; j < i + kDenseWidth; ++j)
            {
                ++row[ids_[j]];
            }
        }
    }

    [[nodiscard]] Candidate DenseMode(int left, int right) const
    {
        // 上位ビットに頻度、下位9ビットにIDを入れると、最大値から両方が分かる。
        const int first = left / kDenseWidth + (left % kDenseWidth != 0);
        const int last = right / kDenseWidth;
        if (right - left <= std::max(64, stride_ / 4))
        {
            alignas(64) std::array<std::uint32_t, kDenseLimit> scores;
            for (int i = left; i < right; ++i)
            {
                scores[ids_[i]] = ids_[i];
            }
            std::uint32_t best = 0;
            for (int i = left; i < right; ++i)
            {
                best = std::max(best, scores[ids_[i]] += kDenseLimit);
            }
            return {static_cast<int>(best % kDenseLimit), static_cast<int>(best / kDenseLimit)};
        }
        // 16種類までは得点が64バイトに収まるので、端数も得点に直接加える。
        if (stride_ == 16)
        {
            const auto *a = dense_.data() + static_cast<std::size_t>(first) * stride_;
            const auto *b = dense_.data() + static_cast<std::size_t>(last) * stride_;
            alignas(64) std::array<std::uint32_t, 16> scores;
            for (int i = 0; i < 16; ++i)
            {
                scores[i] = (b[i] - a[i]) * 16 + i;
            }
            for (int i = left; i < first * kDenseWidth; ++i)
            {
                scores[ids_[i]] += 16;
            }
            for (int i = last * kDenseWidth; i < right; ++i)
            {
                scores[ids_[i]] += 16;
            }
            const auto best = *std::max_element(scores.begin(), scores.end());
            return {static_cast<int>(best % 16), static_cast<int>(best / 16)};
        }
        // それ以外は個数だけを保持し、最大値の計算時に得点に変換する。
        alignas(64) std::array<std::uint16_t, kDenseLimit> counts;
        // 両端の余りが長ければ、外側の境界までの個数から余分な分を引く。
        const int inner_left = first * kDenseWidth, inner_right = last * kDenseWidth;
        const bool outside = (inner_left - left) + (right - inner_right) > 3 * kDenseWidth / 2
                             && last < size() / kDenseWidth;
        const auto *a = dense_.data() + static_cast<std::size_t>(first - outside) * stride_;
        const auto *b = dense_.data() + static_cast<std::size_t>(last + outside) * stride_;
        for (int i = 0; i < stride_; ++i)
        {
            counts[i] = b[i] - a[i];
        }
        if (outside)
        {
            for (int i = inner_left - kDenseWidth; i < left; ++i)
            {
                --counts[ids_[i]];
            }
            for (int i = right; i < inner_right + kDenseWidth; ++i)
            {
                --counts[ids_[i]];
            }
        }
        else
        {
            for (int i = left; i < first * kDenseWidth; ++i)
            {
                ++counts[ids_[i]];
            }
            for (int i = last * kDenseWidth; i < right; ++i)
            {
                ++counts[ids_[i]];
            }
        }
        std::uint32_t best = 0;
        for (int i = 0; i < stride_; ++i)
        {
            best = std::max(best, static_cast<std::uint32_t>(counts[i] * kDenseLimit + i));
        }
        return {static_cast<int>(best % kDenseLimit), static_cast<int>(best / kDenseLimit)};
    }

    void BuildIndex(const std::vector<int> &offsets)
    {
        // 幅を √n 程度の2冪にし、ブロック番号をシフトで求める。
        shift_ = BlockShift();
        if (max_count_ <= 16)
        {
            shift_ = std::min(shift_, 3);
        }
        else if (alphabet_.size() > ids_.size() / 8)
        {
            shift_ = std::max(0, shift_ - 2);
        }
        width_ = 1 << shift_;
        const int blocks = (size() - 1) / width_ + 1;
        cap_ = std::min(max_count_, 2 * width_) + 1;
        full_.assign(ids_.size(), size());
        for (std::size_t id = 0; id < alphabet_.size(); ++id)
        {
            const int count = offsets[id + 1] - offsets[id];
            if (count == max_count_)
            {
                auto &end = full_[positions_[offsets[id]]];
                end = std::min(end, positions_[offsets[id + 1] - 1]);
            }
            if (count >= cap_)
            {
                heavy_.push_back(static_cast<int>(id));
            }
        }
        for (int i = size() - 1; i > 0; --i)
        {
            full_[i - 1] = std::min(full_[i - 1], full_[i]);
        }
        if (heavy_.size() == 1)
        {
            prefix_.resize(ids_.size() + 1);
            for (std::size_t i = 0; i < ids_.size(); ++i)
            {
                prefix_[i + 1] = prefix_[i] + (ids_[i] == heavy_.front());
            }
        }
        else
        {
            // 頻出値だけ、各境界より前の出現数を横に並べる。
            prefix_.resize((size() / width_ + 1) * heavy_.size());
            for (std::size_t i = 0; i < heavy_.size(); ++i)
            {
                const int id = heavy_[i];
                for (int p = offsets[id]; p < offsets[id + 1]; ++p)
                {
                    const int block = positions_[p] >> shift_;
                    if (block < size() / width_)
                    {
                        ++prefix_[(block + 1) * heavy_.size() + i];
                    }
                }
            }
            for (std::size_t i = heavy_.size(); i < prefix_.size(); ++i)
            {
                prefix_[i] += prefix_[i - heavy_.size()];
            }
        }
        if (heavy_.size() == alphabet_.size())
        {
            return;
        }
        rises_.assign(static_cast<std::size_t>(blocks) * cap_, size());
        for (std::size_t id = 0; id < alphabet_.size(); ++id)
        {
            int previous = -1;
            for (int p = offsets[id]; p < offsets[id + 1]; ++p)
            {
                const int block = positions_[p] >> shift_;
                // 同じブロックでは、この値の初出から数えた方が各頻度に早く達する。
                if (block == previous)
                {
                    continue;
                }
                previous = block;
                int *row = rises_.data() + static_cast<std::size_t>(block) * cap_;
                const int length = std::min(cap_, offsets[id + 1] - p);
                for (int j = 0; j < length; ++j)
                {
                    row[j] = std::min(row[j], positions_[p + j]);
                }
            }
        }
        // 右側のブロックを起点とする候補も取り込む。
        for (int i = blocks - 2; i >= 0; --i)
        {
            int *row = rises_.data() + static_cast<std::size_t>(i) * cap_;
            for (int j = 0; j < cap_; ++j)
            {
                row[j] = std::min(row[j], row[j + cap_]);
            }
        }
    }
};

template <class T, class Allocator>
StaticRangeMode(const std::vector<T, Allocator> &)
    -> StaticRangeMode<T>;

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


#include <vector>

int main()
{
    int n = 0, q = 0;
    verify_in >> n >> q;
    std::vector<int> data(n);
    for (auto &value : data)
    {
        verify_in >> value;
    }
    const StaticRangeMode<int> mode(data);
    while (q-- > 0)
    {
        int left = 0, right = 0;
        verify_in >> left >> right;
        const auto [value, count] = *mode.query(left, right);
        verify_out << value << ' ' << count << '\n';
    }
}
