// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: String/Repeated_Subsequence.cpp
// 参考（周期列での照会）: https://atcoder.jp/contests/abc346/tasks/abc346_f
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/repeated_subsequence.md
//
// API一覧
// RepeatedSubsequenceIndex(cycle): 各バイトの出現位置を記録。O(n+256)時間・領域、nはcycleの長さ。コピーは独立し、移動元は空。
// contains_expanded(copies,target,repetitions): cycleをcopies回並べた列に、targetの各バイトをその場でrepetitions個に増やした部分列があるか。
// max_repetition(copies,target,limit): 条件を満たす0以上limit以下の最大repetitions。limit既定はUINT64_MAX、空targetはlimit。
// max_repetitionは頻出バイトの照会を64バイト単位でまとめる。追加領域はO(1+target.size())。
// 空列・0回の照会可。回数はuint64_t。繰り返した文字列を実体化しない。
// mをtargetの長さとし、contains_expandedはO(1+m*log(n+2))、max_repetitionはO(1+m*log(n+2)*log(limit+2))時間。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_REPEATED_SUBSEQUENCE_DEFINED
#define SIRKIT_REPEATED_SUBSEQUENCE_DEFINED

class RepeatedSubsequenceIndex
{
    using Count = std::uint64_t;
    std::array<std::vector<std::size_t>, 256> positions_;

    // 64バイトの区間より前の出現数と、区間内の出現位置。
    struct Block
    {
        Count before = 0;
        Count mask = 0;
    };
    using Ranks = std::array<std::vector<Block>, 256>;

    [[nodiscard]] Count rank(unsigned char byte, std::size_t offset, const Ranks *ranks) const
    {
        if (ranks && !(*ranks)[byte].empty())
        {
            const auto &block = (*ranks)[byte][offset / 64];
            const Count mask = (Count{1} << (offset % 64)) - 1;
            return block.before + static_cast<Count>(std::popcount(block.mask & mask));
        }
        const auto &positions = positions_[byte];
        return static_cast<Count>(std::lower_bound(positions.begin(), positions.end(), offset) - positions.begin());
    }

public:
    explicit RepeatedSubsequenceIndex(std::string_view cycle)
    {
        for (std::size_t i = 0; i < cycle.size(); ++i)
        {
            positions_[static_cast<unsigned char>(cycle[i])].push_back(i);
        }
    }

    RepeatedSubsequenceIndex(const RepeatedSubsequenceIndex &) = default;

    RepeatedSubsequenceIndex(RepeatedSubsequenceIndex &&other) noexcept
    {
        positions_.swap(other.positions_);
    }

    RepeatedSubsequenceIndex &operator=(RepeatedSubsequenceIndex other) noexcept
    {
        positions_.swap(other.positions_);
        return *this;
    }

    [[nodiscard]] bool contains_expanded(Count copies, std::string_view target, Count repetitions) const
    {
        if (repetitions == 0 || target.empty())
        {
            return true;
        }
        return fits(copies, target, repetitions, nullptr);
    }

private:
    [[nodiscard]] bool fits(Count copies, std::string_view target, Count repetitions, const Ranks *ranks) const
    {
        Count copy = 0;
        std::size_t offset = 0;
        for (const char byte : target)
        {
            const auto &positions = positions_[static_cast<unsigned char>(byte)];
            if (positions.empty())
            {
                return false;
            }
            const Count frequency = positions.size();
            const Count start = rank(static_cast<unsigned char>(byte), offset, ranks);
            Count advance = (repetitions - 1) / frequency;
            const Count remainder = (repetitions - 1) % frequency;
            const Count available = frequency - start;
            // 周期内の出現番号と周期を分け、回数と文字列長の積を取らない。
            const bool wrap = remainder >= available;
            advance += wrap;
            const Count position = wrap ? remainder - available : start + remainder;
            if (advance >= copies - copy)
            {
                return false;
            }
            copy += advance;
            offset = positions[static_cast<std::size_t>(position)] + 1;
        }
        return true;
    }

public:
    [[nodiscard]] Count max_repetition(Count copies, std::string_view target,
                                       Count limit = std::numeric_limits<Count>::max()) const
    {
        if (target.empty())
        {
            return limit;
        }
        if (copies == 0 || limit == 0)
        {
            return 0;
        }
        std::array<Count, 256> needed{};
        for (const char byte : target)
        {
            ++needed[static_cast<unsigned char>(byte)];
        }
        Count high = limit;
        Count largest = 0;
        for (std::size_t byte = 0; byte < needed.size(); ++byte)
        {
            if (needed[byte] == 0)
            {
                continue;
            }
            const Count frequency = positions_[byte].size();
            largest = std::max(largest, frequency);
            if (frequency <= std::numeric_limits<Count>::max() / copies)
            {
                high = std::min(high, frequency * copies / needed[byte]);
            }
        }
        if (contains_expanded(copies, target, high))
        {
            return high;
        }
        if (target.size() < 64 || high < 8)
        {
            return search(copies, target, 0, high - 1, nullptr);
        }
        std::size_t length = 0;
        for (const auto &list : positions_)
        {
            length += list.size();
        }
        Count low = 0;
        --high;
        narrow_bounds(copies, target.size(), needed, largest, low, high);
        Ranks ranks;
        // offset が周期末尾ちょうどのときも引けるようにする。
        const auto blocks = length / 64 + 1;
        for (std::size_t byte = 0; byte < needed.size(); ++byte)
        {
            // 表の初期化と出現位置の走査を、目標中の出現数に比例する範囲に抑える。
            if (needed[byte] < (blocks + 3) / 4 || positions_[byte].size() < 16 ||
                positions_[byte].size() / 16 > needed[byte])
            {
                continue;
            }
            auto &table = ranks[byte];
            table.resize(blocks);
            for (const auto pos : positions_[byte])
            {
                table[pos / 64].mask |= Count{1} << (pos % 64);
            }
            Count before = 0;
            for (auto &block : table)
            {
                block.before = before;
                before += static_cast<Count>(std::popcount(block.mask));
            }
        }
        return search(copies, target, low, high, &ranks);
    }

private:
    void narrow_bounds(Count copies, Count size, const std::array<Count, 256> &needed,
                       Count largest, Count &low, Count &high) const
    {
        // 1バイト分の照合で進む周期数は (mid-1)/frequency またはその次の整数。
        // 探索範囲が広いうちは、出現順を調べずに上下界だけで絞れることが多い。
        while (high - low > largest)
        {
            const Count mid = low + (high - low) / 2;
            Count remaining = copies;
            for (std::size_t byte = 0; byte < needed.size(); ++byte)
            {
                if (needed[byte] == 0)
                {
                    continue;
                }
                const Count steps = (mid - 1) / positions_[byte].size();
                if (steps > (remaining - 1) / needed[byte])
                {
                    remaining = 0;
                    break;
                }
                remaining -= steps * needed[byte];
            }
            if (remaining == 0)
            {
                high = mid - 1;
            }
            else if (remaining > size)
            {
                low = mid;
            }
            else
            {
                // 反復数を最大頻度ぶん変えると、各商が少なくとも1ずつ変わる。
                low = mid - std::min(mid - low, largest);
                high = mid + std::min(high - mid, largest - 1);
                break;
            }
        }
    }

    [[nodiscard]] Count search(Count copies, std::string_view target, Count low, Count high, const Ranks *ranks) const
    {
        while (low < high)
        {
            const Count distance = high - low;
            const Count mid = low + distance / 2 + distance % 2;
            if (fits(copies, target, mid, ranks))
            {
                low = mid;
            }
            else
            {
                high = mid - 1;
            }
        }
        return low;
    }
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
