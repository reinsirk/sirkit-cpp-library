// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Static_Range_Mode.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/static_range_mode.md
//
// API一覧
// StaticRangeMode: std::vectorを渡して要素型を推論できる。
// StaticRangeMode<T>(values): 長さnの静的な列を前計算する。O(1+n√n)時間・O(n+1)領域。
// query(l,r): 半開区間[l,r)の最頻値1つと出現回数のpairを返す。空区間はnullopt。O(√n+1)。
// size(): 要素数を返す。O(1)。添字は0始まり、n<=INT_MAX。Tは全順序付きでコピー可能。
// 前計算後は、照会の一覧を用意せず1件ずつ答えられる。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cmath>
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

        alphabet_.assign(input.begin(), input.end());
        std::sort(alphabet_.begin(), alphabet_.end());
        alphabet_.erase(std::unique(alphabet_.begin(), alphabet_.end()), alphabet_.end());

        ids_.resize(input.size());
        std::vector<int> offsets(alphabet_.size() + 1);
        for (std::size_t i = 0; i < input.size(); ++i)
        {
            const auto id = std::lower_bound(alphabet_.begin(), alphabet_.end(), input[i]) - alphabet_.begin();
            ids_[i] = static_cast<int>(id);
            ++offsets[id + 1];
        }
        max_count_ = *std::max_element(offsets.begin(), offsets.end());
        std::partial_sum(offsets.begin(), offsets.end(), offsets.begin());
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
        BuildBlockModes();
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

        const int first_block = left / block_size_ + (left % block_size_ != 0);
        const int last_block = right / block_size_;
        Candidate best{};
        int left_end = right;
        int right_begin = right;
        if (first_block < last_block)
        {
            best = block_modes_[TableIndex(first_block, last_block - 1)];
            if (best.count == max_count_)
            {
                return std::pair<T, int>{alphabet_[best.id], best.count};
            }
            left_end = first_block * block_size_;
            right_begin = last_block * block_size_;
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
    std::vector<Candidate> block_modes_;
    int max_count_ = 0;
    int block_size_ = 1, blocks_ = 0;

    [[nodiscard]] std::size_t TableIndex(int first, int last) const noexcept
    {
        // 終了ブロックごとに、開始位置が0からlastまでの候補を並べる。
        return static_cast<std::size_t>(last) * (last + 1) / 2 + first;
    }

    void BuildBlockModes()
    {
        // 端の走査が軽いため、ブロックを少し広げて前計算の走査回数を抑える。
        block_size_ = static_cast<int>(std::sqrt(size()) * 1.125) + 1;
        blocks_ = size() / block_size_;
        block_modes_.resize(TableIndex(0, blocks_));
        std::vector<int> counts(alphabet_.size());
        for (int first = 0; first < blocks_; ++first)
        {
            std::fill(counts.begin(), counts.end(), 0);
            Candidate best{};
            int i = first * block_size_;
            for (int last = first; last < blocks_; ++last)
            {
                const int end = (last + 1) * block_size_;
                if (best.count < max_count_)
                {
                    for (; i < end; ++i)
                    {
                        const auto id = ids_[i];
                        const auto count = ++counts[id];
                        if (count > best.count)
                        {
                            best = {id, count};
                        }
                    }
                }
                block_modes_[TableIndex(first, last)] = best;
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
