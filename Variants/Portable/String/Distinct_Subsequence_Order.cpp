// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: String/Distinct_Subsequence_Order.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/distinct_subsequence_order.md
//
// API一覧
// DistinctSubsequenceOrder(text): 空でない相異なる部分列を、符号なしバイトの辞書順で索引化する。O(n+1)時間・領域。
// size(): 元の列の長さ。count_distinct(): 空でない部分列の種類数。各O(1)。
// kth_smallest(rank): 辞書順で1始まりのrank番目の部分列を返す。範囲外ならnullopt。
// rank_of(pattern): 空でない部分列の辞書順順位。該当しなければnullopt。
// prefix_count(prefix): prefixで始まる空でない部分列の種類数。空のprefixなら全種類数。
// 個数とrank_ofの結果はUINT64_MAXで上限をとる。kth_smallestは表せる順位まで正確。
// byte種類数σ、入力または出力の長さkに対し、kth_smallest/rank_ofはO(σk+1)、prefix_countはO(k+1)。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DISTINCT_SUBSEQUENCE_ORDER_DEFINED
#define SIRKIT_DISTINCT_SUBSEQUENCE_ORDER_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline constexpr std::uint64_t kSubsequenceCountCap = std::numeric_limits<std::uint64_t>::max();

inline constexpr std::uint64_t add_subsequence_counts(std::uint64_t left, std::uint64_t right) noexcept
{
    return left + std::min(kSubsequenceCountCap - left, right);
}

inline std::size_t subsequence_slot_count(std::size_t size)
{
    if (size >= std::vector<std::uint64_t>().max_size())
    {
        throw std::length_error("DistinctSubsequenceOrder: text is too long");
    }
    return size + 1;
}
} // namespace reinsirk::detail

class DistinctSubsequenceOrder
{
private:
    static constexpr unsigned kAlphabetSize = 256;

    struct Index
    {
        static constexpr std::size_t kBlockSize = 1024;
        using Row = std::array<std::size_t, kAlphabetSize>;

        explicit Index(std::string_view input)
        {
            suffix_count.reserve(detail::subsequence_slot_count(input.size()));
            text = input;
            // 接尾辞の長さ順に記録する。一度上限に達したら、長い接尾辞もすべて上限。
            suffix_count.push_back(0);
            std::array<std::uint64_t, kAlphabetSize> starting_count{};
            for (std::size_t i = text.size(); i != 0;)
            {
                const auto following = suffix_count.back();
                if (following == detail::kSubsequenceCountCap)
                {
                    break;
                }
                auto &branch = starting_count[static_cast<unsigned char>(text[--i])];
                suffix_count.push_back(detail::add_subsequence_counts(following - branch, following + 1));
                branch = following + 1;
            }
            // 末尾から kBlockSize バイトごとに、それより右の最初の出現だけを保存する。
            first.fill(text.size());
            later.reserve((text.size() + kBlockSize - 1) / kBlockSize);
            for (std::size_t end = text.size(); end != 0;)
            {
                later.push_back(first);
                const auto begin = end - std::min(end, kBlockSize);
                while (end > begin)
                {
                    --end;
                    first[static_cast<unsigned char>(text[end])] = end;
                }
            }
            for (unsigned code = 0; code < kAlphabetSize; ++code)
            {
                if (first[code] < text.size())
                {
                    alphabet.push_back(static_cast<unsigned char>(code));
                }
            }
        }

        [[nodiscard]] std::size_t next_position(unsigned char symbol, std::size_t start) const
        {
            const auto length = text.size() - start;
            if (length == 0 || static_cast<unsigned char>(text[start]) == symbol)
            {
                return start;
            }
            // 調べるのはこの区画の残りだけ。見つからなければ次の区画以降の表を引く。
            const auto block = (length - 1) / kBlockSize;
            const auto part = std::string_view(text).substr(start, length - block * kBlockSize);
            const auto offset = part.find(static_cast<char>(symbol));
            return offset == std::string_view::npos ? later[block][symbol] : start + offset;
        }

        // 存在しないバイトや短い照会では、先頭から見た表だけで済むことが多い。
        [[nodiscard]] std::size_t first_available(unsigned char symbol, std::size_t start) const
        {
            return start <= first[symbol] ? first[symbol] : next_position(symbol, start);
        }

        [[nodiscard]] std::uint64_t continuation_count(std::size_t position) const noexcept
        {
            const auto length = text.size() - position - 1;
            return detail::add_subsequence_counts(1, suffix_count[std::min(length, suffix_count.size() - 1)]);
        }

        std::string text;
        std::vector<Row> later;
        std::vector<unsigned char> alphabet;
        std::vector<std::uint64_t> suffix_count;
        Row first;
    };

public:
    explicit DistinctSubsequenceOrder(std::string_view text) : index_(std::make_shared<Index>(text))
    {
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return index_ ? index_->text.size() : 0;
    }

    [[nodiscard]] std::uint64_t count_distinct() const noexcept
    {
        return index_ ? index_->suffix_count.back() : 0;
    }

    [[nodiscard]] std::optional<std::string> kth_smallest(std::uint64_t rank) const
    {
        if (rank == 0 || rank > count_distinct())
        {
            return std::nullopt;
        }
        std::string answer;
        std::size_t start = 0;
        // first より小さい枝を飛ばした総数が skipped。枝の先頭位置の最小値が limit。
        // その位置を追い越さず、残り順位が skipped より大きければ同じ枝を飛ばせる。
        std::size_t limit = size(), first = 0;
        std::uint64_t skipped = 0;
        while (rank != 0)
        {
            if (start > limit || rank <= skipped)
            {
                limit = size();
                first = 0;
                skipped = 0;
            }
            rank -= skipped;
            // 残りの順位は、いずれかのバイトで始まる枝に必ず含まれる。
            for (std::size_t i = first;; ++i)
            {
                const auto symbol = index_->alphabet[i];
                const auto next = index_->next_position(symbol, start);
                if (next == size())
                {
                    continue;
                }
                const auto branch = index_->continuation_count(next);
                if (rank <= branch)
                {
                    first = i;
                    answer.push_back(static_cast<char>(symbol));
                    start = next + 1;
                    --rank;
                    break;
                }
                limit = std::min(limit, next);
                // 飛ばす総数はこの段の開始時の順位より小さいため、あふれない。
                skipped += branch;
                rank -= branch;
            }
        }
        return answer;
    }

    [[nodiscard]] std::optional<std::uint64_t> rank_of(std::string_view pattern) const
    {
        if (pattern.empty() || !index_)
        {
            return std::nullopt;
        }
        std::size_t start = 0;
        std::uint64_t rank = 0;
        std::size_t limit = size();
        std::uint64_t skipped = 0;
        unsigned previous = kAlphabetSize; // 同じバイトが続き、start が limit 以下なら件数を再利用。
        for (const char byte : pattern)
        {
            const auto symbol = static_cast<unsigned char>(byte);
            const auto next = index_->first_available(symbol, start);
            if (next == size())
            {
                return std::nullopt;
            }
            if (rank != detail::kSubsequenceCountCap)
            {
                if (previous != symbol || start > limit)
                {
                    skipped = 0;
                    limit = size();
                    for (std::size_t i = 0; index_->alphabet[i] != symbol; ++i) // symbol は上で出現を確認済み。
                    {
                        const auto pos = index_->first_available(index_->alphabet[i], start);
                        if (pos != size())
                        {
                            limit = std::min(limit, pos);
                            skipped = detail::add_subsequence_counts(skipped, index_->continuation_count(pos));
                        }
                    }
                    previous = symbol;
                }
                rank = detail::add_subsequence_counts(rank, skipped);
            }
            rank = detail::add_subsequence_counts(rank, 1);
            start = next + 1;
        }
        return rank;
    }

    [[nodiscard]] std::uint64_t prefix_count(std::string_view prefix) const
    {
        if (prefix.empty())
        {
            return count_distinct();
        }
        if (!index_)
        {
            return 0;
        }
        std::size_t start = 0;
        for (const char byte : prefix)
        {
            const auto next = index_->first_available(static_cast<unsigned char>(byte), start);
            if (next == size())
            {
                return 0;
            }
            start = next + 1;
        }
        return index_->continuation_count(start - 1);
    }

private:
    // 索引は読み取り専用。同じ文字列を索引化したコピーが共用する。
    std::shared_ptr<const Index> index_;
};
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
