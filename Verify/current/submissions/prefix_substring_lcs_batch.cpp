#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 591d259108dd0ec31bf6195da933c610965ce7d84a2564efbbfbd4f0262967c2
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3")
#endif
// Verify: https://judge.yosupo.jp/problem/prefix_substring_lcs
// Submission: https://judge.yosupo.jp/submission/427374

// Library: String/Prefix_Substring_LCS_Batch.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（差分のビット並列更新）: https://allisons.org/ll/Publications/1986IPL/
// 参考（seaweed法）: https://arxiv.org/abs/0707.3619
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/prefix_substring_lcs_batch.md
//
// API一覧
// PrefixSubstringLCSQuery{a,b,c}: s[0,a)とt[b,c)を指定。0始まりのuint32_t。空区間も可。
// prefix_substring_lcs_batch(s,t,queries): 各組の最長共通部分列の長さをバイト単位で求め、入力順に返す。
// 文字列長M,N、照会数Qに対して最悪O((M+N+MN+Q+1) log(N+2))時間・O(M+N log(N+2)+Q+1)領域。
// 始点が少ないときなどは、同じ始点の照会でビット並列DPを共有する。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PREFIX_SUBSTRING_LCS_BATCH_DEFINED
#define SIRKIT_PREFIX_SUBSTRING_LCS_BATCH_DEFINED

struct PrefixSubstringLCSQuery
{
    std::uint32_t a, b, c;
};

namespace detail
{
struct BatchLCSGroup
{
    std::uint32_t end = 0, words = 0;
    std::size_t offset = 0;
};

template <class Count>
inline void BatchLCSByStartImpl(std::string_view s, std::string_view t, std::uint32_t origin, std::span<const PrefixSubstringLCSQuery> queries, std::span<BatchLCSGroup> groups, std::size_t saved_words, std::span<std::uint32_t> answer)
{
    using Word = std::uint64_t;
    // 16ビットの累計値を使うときは、ビット列も16ビット単位で格納し、語間の余白を省く。
    using Bits = std::conditional_t<std::is_same_v<Count, std::uint16_t>, std::array<std::uint16_t, 4>, Word>;
    struct Block
    {
        Bits bits;
        Count before;
    };
    const auto width = 1 + (s.size() - 1) / 64;
    std::array<std::vector<Word>, 256> masks;
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        auto &mask = masks[static_cast<unsigned char>(s[i])];
        if (mask.empty())
        {
            mask.resize(width);
        }
        mask[i / 64] |= Word{1} << (i % 64);
    }
    std::vector<Word> state(width);
    const bool save = saved_words != 0;
    auto data = std::make_unique_for_overwrite<Block[]>(save ? saved_words : width);
    const auto read = [](const Block *row, std::uint32_t a)
    {
        const auto &block = row[(a - 1) / 64];
        return block.before + static_cast<std::uint32_t>(std::popcount(std::bit_cast<Word>(block.bits) & (~Word{0} >> (63 - (a - 1) % 64))));
    };

    // 全行を保存しない場合は、まず左端ごと、次に右端ごとに照会を連結する。
    const auto none = queries.size();
    std::vector<std::size_t> next, by_end;
    if (!save)
    {
        next.resize(none);
        by_end.resize(t.size(), none);
        for (auto &group : groups)
        {
            group.offset = none;
        }
        for (std::size_t i = 0; i < none; ++i)
        {
            const auto [a, b, c] = queries[i];
            if (a != 0 && b != c)
            {
                next[i] = std::exchange(groups[b - origin].offset, i);
            }
        }
    }
    auto *row = data.get();
    for (std::size_t b = 0; b < groups.size(); ++b)
    {
        auto &group = groups[b];
        if (group.words == 0)
        {
            continue;
        }
        if (save)
        {
            group.offset = static_cast<std::size_t>(row - data.get());
        }
        else
        {
            for (auto i = group.offset; i != none;)
            {
                const auto following = next[i];
                next[i] = std::exchange(by_end[queries[i].c - origin - 1], i);
                i = following;
            }
        }
        std::fill_n(state.begin(), group.words, Word{0});
        for (std::size_t j = b; j < group.end; ++j)
        {
            const auto &mask = masks[static_cast<unsigned char>(t[j])];
            Word carry = 1, borrow = 0;
            std::uint32_t count = 0;
            // X = state | mask, Y = (state << 1) | 1, state = X & ~(X - Y)。
            for (std::size_t i = 0; i < group.words; ++i)
            {
                const Word old = state[i];
                const Word x = old | (mask.empty() ? 0 : mask[i]);
                const Word y = (old << 1) | carry;
                carry = old >> 63;
                const Word difference = x - y - borrow;
                borrow = (x < y) | (difference > x - y);
                state[i] = x & ~difference;
                row[i] = {std::bit_cast<Bits>(state[i]), static_cast<Count>(count)};
                count += static_cast<std::uint32_t>(std::popcount(state[i]));
            }
            if (save)
            {
                row += group.words;
            }
            else
            {
                for (auto i = std::exchange(by_end[j], none); i != none; i = next[i])
                {
                    answer[i] = read(row, queries[i].a);
                }
            }
        }
    }
    if (save)
    {
        for (std::size_t i = 0; i < none; ++i)
        {
            const auto [a, b, c] = queries[i];
            if (a != 0 && b != c)
            {
                const auto &group = groups[b - origin];
                answer[i] = read(data.get() + group.offset + std::size_t{c - b - 1} * group.words, a);
            }
        }
    }
}

inline void BatchLCSByStart(std::string_view s, std::string_view t, std::uint32_t origin, std::span<const PrefixSubstringLCSQuery> queries, std::span<BatchLCSGroup> groups, std::size_t saved_words, std::span<std::uint32_t> answer)
{
    // 先頭から対象の語の手前までの個数は最大でも文字列長より1小さい。
    // 表が小さいときや1行だけ使うときは、64ビットの語をそのまま保持する。
    if (s.size() <= 65536 && saved_words > 16384)
    {
        BatchLCSByStartImpl<std::uint16_t>(s, t, origin, queries, groups, saved_words, answer);
    }
    else
    {
        BatchLCSByStartImpl<std::uint32_t>(s, t, origin, queries, groups, saved_words, answer);
    }
}

// 16分岐の表1段と64ビットのマスクで足りるときは、照会1件も8バイトにまとめる。
inline bool CompactBatchLCS(std::size_t width, std::uint64_t queries)
{
    return width <= 16 * 64 && queries <= UINT32_MAX;
}

// 正のしきい値は重複しない。上位を4ビットずつ絞り、残る64値は1語で数える。
template <class Count>
class BatchLCSWideRank
{
    using Counts = std::array<Count, 17>;
    std::vector<Counts> root_;
    std::vector<std::vector<Counts>> levels_;
    std::vector<std::uint64_t> masks_;

    // 同じ上位桁を持つ値の列に、長さ0の接頭辞の場所を1個ずつ足す。
    static std::size_t Base(std::uint64_t x, unsigned shift)
    {
        const auto group = x >> shift;
        return static_cast<std::size_t>((group << shift) + group);
    }

    static void Append(Counts &counts, const Counts &previous, std::uint32_t digit)
    {
        // counts[d] は今の桁が d 以上の個数。末尾の要素は常に0。
        static constexpr auto increment = []
        {
            std::array<Counts, 16> table{};
            for (unsigned i = 0; i < 16; ++i)
            {
                for (unsigned d = 0; d <= i; ++d)
                {
                    table[i][d] = 1;
                }
            }
            return table;
        }();
        for (unsigned d = 0; d < 16; ++d)
        {
            counts[d] = previous[d] + increment[digit][d];
        }
    }

    unsigned TopShift() const
    {
        return 6 + 4 * static_cast<unsigned>(levels_.size());
    }

public:
    explicit BatchLCSWideRank(std::size_t n) : root_(n + 1), masks_(n + (n - 1) / 64 + 1)
    {
        for (unsigned shift = 10; (std::uint64_t{n} - 1) >> shift; shift += 4)
        {
            levels_.emplace_back(n + ((n - 1) >> shift) + 1);
        }
    }

    void build(std::span<const std::uint32_t> thresholds)
    {
        Counts counts{}, lengths{};
        for (std::size_t j = 0; j < thresholds.size(); ++j)
        {
            if (thresholds[j] != 0)
            {
                const auto x = thresholds[j] - 1;
                const auto top = x >> TopShift();
                Append(counts, counts, top);
                std::size_t length = ++lengths[top];
                for (auto level = levels_.size(); level != 0; --level)
                {
                    const auto shift = static_cast<unsigned>(2 + 4 * level);
                    const auto digit = (x >> shift) & 15;
                    const auto pos = Base(x, shift + 4) + length;
                    auto &rows = levels_[level - 1];
                    Append(rows[pos], rows[pos - 1], digit);
                    length = rows[pos][digit] - rows[pos][digit + 1];
                }
                const auto pos = Base(x, 6) + length;
                masks_[pos] = masks_[pos - 1] | (std::uint64_t{1} << (x % 64));
            }
            root_[j + 1] = counts;
        }
    }

    std::uint32_t query(std::uint32_t b, std::uint32_t c) const
    {
        // [0,c)のうち、しきい値がbより大きい位置を区間長から引く。
        const auto top = b >> TopShift();
        const auto &row = root_[c];
        auto result = c - b - row[top + 1];
        std::size_t length = row[top] - row[top + 1];
        for (auto level = levels_.size(); level != 0; --level)
        {
            const auto shift = static_cast<unsigned>(2 + 4 * level);
            const auto digit = (b >> shift) & 15;
            const auto &counts = levels_[level - 1][Base(b, shift + 4) + length];
            result -= counts[digit + 1];
            length = counts[digit] - counts[digit + 1];
        }
        return result - static_cast<std::uint32_t>(std::popcount(masks_[Base(b, 6) + length] >> (b % 64)));
    }
};

// 右へ渡すしきい値は、文字が一致すれば上から来た値、不一致なら2値の小さい方。
// 下へ渡すのは他方。符号なしの和から一方を引けば、加算があふれても他方が残る。
inline std::uint32_t BatchLCSCell(std::uint32_t old, std::uint32_t &left, bool match)
{
    const auto next = match ? old : std::min(old, left);
    const auto down = old + left - next;
    left = next;
    return down;
}

// 幅1024以下なら、正のしきい値を64値ずつの16組に分ける。各組について
// それより大きい組に入る個数を65倍し、同じ組に入る個数を足す。
// 最大値は960*65+64で16ビットに収まり、商と余りで2つの個数を取り出せる。
class BatchLCSCompactRank
{
    using Counts = std::array<std::uint16_t, 16>;
    std::vector<Counts> root_;
    std::vector<std::uint64_t> masks_;

public:
    explicit BatchLCSCompactRank(std::size_t n) : root_(n + 1), masks_(16 * 65 + n + 1)
    {
    }

    void step(char key, std::string_view t, std::span<std::uint32_t> thresholds)
    {
        static constexpr auto increment = []
        {
            std::array<Counts, 17> table{};
            for (unsigned i = 0; i < 16; ++i)
            {
                for (unsigned j = 0; j <= i; ++j)
                {
                    table[i + 1][j] = i == j ? 1 : 65;
                }
            }
            return table;
        }();
        Counts counts{};
        std::array<unsigned, 17> cursor{};
        for (unsigned i = 0; i < 16; ++i)
        {
            cursor[i + 1] = i * 65;
        }
        // しきい値0は集計しない。分岐を省くため、末尾に最大n回分の書き込み先を置く。
        cursor[0] = 16 * 65;
        std::uint32_t left = 0;
        for (std::size_t j = 0; j < thresholds.size(); ++j)
        {
            const auto value = BatchLCSCell(thresholds[j], left, key == t[j]);
            thresholds[j] = value;
            const auto digit = (value + 63) / 64;
            for (unsigned i = 0; i < 16; ++i)
            {
                counts[i] += increment[digit][i];
            }
            const auto pos = ++cursor[digit];
            masks_[pos] = masks_[pos - 1] | (std::uint64_t{1} << ((value - 1) % 64));
            root_[j + 1] = counts;
        }
    }

    std::uint32_t query(std::uint32_t b, std::uint32_t c) const
    {
        const auto digit = b / 64;
        const auto code = root_[c][digit];
        const auto mask = masks_[digit * 65 + code % 65];
        return c - b - code / 65 - static_cast<std::uint32_t>(std::popcount(mask >> (b % 64)));
    }
};

template <bool Compact, class Count = std::uint32_t>
inline void BatchLCSByPrefix(std::string_view s, std::string_view t, std::uint32_t origin, std::span<const PrefixSubstringLCSQuery> queries, std::span<std::uint32_t> answer, std::vector<std::conditional_t<Compact, std::uint32_t, std::size_t>> end = {})
{
    using Position = std::conditional_t<Compact, std::uint16_t, std::uint32_t>;
    using Index = std::conditional_t<Compact, std::uint32_t, std::size_t>;
    struct Request
    {
        Position b, c;
        Index id;
    };
    if (end.empty())
    {
        end.resize(s.size());
        for (const auto [a, b, c] : queries)
        {
            if (a != 0 && b != c)
            {
                ++end[a - 1];
            }
        }
    }
    std::size_t count = 0;
    for (auto &offset : end)
    {
        count += std::exchange(offset, static_cast<Index>(count));
    }
    auto requests = std::make_unique_for_overwrite<Request[]>(count);
    for (std::size_t i = 0; i < queries.size(); ++i)
    {
        const auto [a, b, c] = queries[i];
        if (a != 0 && b != c)
        {
            requests[end[a - 1]++] = {static_cast<Position>(b - origin), static_cast<Position>(c - origin), static_cast<Index>(i)};
        }
    }
    std::vector<std::uint32_t> thresholds(t.size());
    std::iota(thresholds.begin(), thresholds.end(), std::uint32_t{1});
    std::conditional_t<Compact, BatchLCSCompactRank, BatchLCSWideRank<Count>> rank(t.size());
    std::size_t first = 0;
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        // 短い表で照会がある行では、しきい値の更新と表の構築を同時に行う。
        if constexpr (Compact)
        {
            if (first != end[i])
            {
                rank.step(s[i], t, thresholds);
            }
        }
        if (!Compact || first == end[i])
        {
            std::uint32_t left = 0;
            for (std::size_t j = 0; j < t.size(); ++j)
            {
                thresholds[j] = BatchLCSCell(thresholds[j], left, s[i] == t[j]);
            }
        }
        if constexpr (!Compact)
        {
            if (first != end[i])
            {
                rank.build(thresholds);
            }
        }
        for (; first < end[i]; ++first)
        {
            const auto [b, c, id] = requests[first];
            answer[id] = rank.query(b, c);
        }
    }
}
} // namespace detail

inline std::vector<std::uint32_t> prefix_substring_lcs_batch(std::string_view s, std::string_view t, std::span<const PrefixSubstringLCSQuery> queries)
{
    std::vector<std::uint32_t> answer(queries.size());
    // 1照会あたり8語の保存を目安に、ビット並列DPで更新する語数の上限を決める。
    // 各照会は12バイト以上なので、8倍した照会数はsize_tに収まる。
    const auto budget_for = [&](std::uint64_t m, std::uint64_t n)
    {
        const auto cells = m * n;
        return std::max<std::uint64_t>({m, n, 8 * queries.size() < cells ? cells : cells / 2 + queries.size() / 6});
    };
    // 始点が異なる照会だけを足せば更新語数の下限になる。衝突した始点は数えない。
    // 下限だけでしきい値方式に決まれば、始点ごとの集計を省ける。
    std::uint64_t sample = 0;
    std::vector<std::uint32_t> histogram;
    if (queries.size() > 4096)
    {
        std::array<bool, 1024> seen{};
        for (const auto [a, b, c] : queries.first(1024))
        {
            if (a != 0 && b < c && !seen[b % 1024])
            {
                seen[b % 1024] = true;
                const auto words = std::uint64_t{c - b} * (1U + (a - 1) / 64);
                // 小さく見積もってもよいので、1024項を安全に加算できる範囲に抑える。
                sample += std::min<std::uint64_t>(words, UINT32_MAX);
            }
        }
        // 上限は文字列を短くしても増えない。切り詰める前に上限を超えていれば、
        // 範囲の検査と同時に接頭辞ごとの照会数を集計できる。
        if (s.size() <= 4096 && detail::CompactBatchLCS(t.size(), queries.size()) && sample > budget_for(s.size(), t.size()))
        {
            histogram.resize(s.size());
        }
    }
    std::uint32_t m = 0, origin = UINT32_MAX, last = 0;
    const auto scan = [&](auto consume)
    {
        for (const auto [a, b, c] : queries)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (a > s.size() || c > t.size() || b > c)
            {
                throw std::out_of_range("prefix_substring_lcs_batch: invalid prefix or substring");
            }
#endif
            if (a == 0 || b == c)
            {
                continue;
            }
            consume(a, b, c);
            m = std::max(m, a);
            origin = std::min(origin, b);
            last = std::max(last, c);
        }
    };
    std::vector<detail::BatchLCSGroup> storage;
    const auto record = [](detail::BatchLCSGroup &group, std::uint32_t a, std::uint32_t end)
    {
        group.end = std::max(group.end, end);
        group.words = std::max(group.words, 1U + (a - 1) / 64);
    };
    if (!histogram.empty())
    {
        scan([&](auto a, auto, auto)
             {
                 ++histogram[a - 1];
             });
    }
    else if (sample != 0 && t.size() <= 4096)
    {
        storage.resize(t.size());
        scan([&](auto a, auto b, auto c)
             {
                 record(storage[b], a, c);
             });
    }
    else
    {
        scan([](auto, auto, auto) {});
    }
    if (m == 0)
    {
        return answer;
    }
    s = s.substr(0, m);
    t = t.substr(origin, last - origin);
    const auto by_prefix = [&]
    {
        if (detail::CompactBatchLCS(t.size(), queries.size()))
        {
            detail::BatchLCSByPrefix<true>(s, t, origin, queries, answer, std::move(histogram));
        }
        else if (t.size() <= UINT16_MAX)
        {
            detail::BatchLCSByPrefix<false, std::uint16_t>(s, t, origin, queries, answer);
        }
        else
        {
            detail::BatchLCSByPrefix<false>(s, t, origin, queries, answer);
        }
    };
    const auto budget = budget_for(m, t.size());
    if (sample > budget)
    {
        by_prefix();
        return answer;
    }
    std::span<detail::BatchLCSGroup> groups;
    const auto capacity = std::max({s.size(), t.size(), 8 * queries.size()});
    if (storage.empty())
    {
        storage.resize(t.size());
        groups = storage;
        for (const auto [a, b, c] : queries)
        {
            if (a != 0 && b != c)
            {
                record(groups[b - origin], a, c - origin);
            }
        }
    }
    else
    {
        groups = std::span(storage).subspan(origin, t.size());
        for (auto &group : groups)
        {
            if (group.words != 0)
            {
                group.end -= origin;
            }
        }
    }
    std::uint64_t work = 0;
    for (std::size_t b = 0; b < groups.size(); ++b)
    {
        const auto &group = groups[b];
        if (group.words != 0)
        {
            const auto add = std::uint64_t{group.end - b} * group.words;
            if (add > budget - work)
            {
                by_prefix();
                return answer;
            }
            work += add;
        }
    }
    detail::BatchLCSByStart(s, t, origin, queries, groups, work <= capacity ? static_cast<std::size_t>(work) : 0, answer);
    return answer;
}
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#if defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD)
#include <immintrin.h>
#endif

namespace
{
using Query = sirkit::PrefixSubstringLCSQuery;

#if defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD)
// 3個の整数の終端を x, y, z とする。各欄は1～4桁なので下位2ビットで x が分かる。
// x を引いて4で割ると、次の2ビットで y を連続する4候補から選べる。z も同様。
constexpr unsigned shuffle_index(unsigned x, unsigned y, unsigned z)
{
    return (x + 4 * y + 16 * z) % 64;
}

constexpr auto shuffles = []
{
    std::array<std::array<unsigned char, 16>, 64> table{};
    for (unsigned x = 1; x <= 4; ++x)
    {
        for (unsigned y = x + 2; y <= x + 5; ++y)
        {
            for (unsigned z = y + 2; z <= y + 5; ++z)
            {
                auto &row = table[shuffle_index(x, y, z)];
                row.fill(0x80);
                for (unsigned i = 0; i < x; ++i) row[4 + i - x] = static_cast<unsigned char>(i);
                for (unsigned i = x + 1; i < y; ++i) row[8 + i - y] = static_cast<unsigned char>(i);
                for (unsigned i = y + 1; i < z; ++i) row[12 + i - z] = static_cast<unsigned char>(i);
            }
        }
    }
    return table;
}();

unsigned spaces(const unsigned char *data)
{
    const auto bytes = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(data));
    return static_cast<unsigned>(_mm256_movemask_epi8(_mm256_cmpgt_epi8(_mm256_set1_epi8('!'), bytes)));
}
#endif

class QueryInput
{
    static constexpr std::size_t block = 1 << 16;
    alignas(64) unsigned char data_[block];
    std::size_t pos_ = 0, size_ = 0;

    bool number(std::uint32_t &value)
    {
        value = 0;
        bool found = false;
        for (;;)
        {
            if (pos_ == size_)
            {
                size_ = std::fread(data_, 1, block, stdin);
                pos_ = 0;
                if (!size_) return found;
            }
            const unsigned c = data_[pos_++];
            if (c <= ' ')
            {
                if (found) return true;
            }
            else
            {
                value = 10 * value + c - '0';
                found = true;
            }
        }
    }

public:
    bool read(std::span<Query> queries)
    {
        for (std::size_t j = 0; j < queries.size();)
        {
#if defined(__AVX2__) && !defined(SIRKIT_DISABLE_SIMD)
            // 1行は区切りを含めて6～15バイト。先頭が0,6,...,48なら最大9行。
            if (size_ - pos_ >= 64 && queries.size() - j >= 9)
            {
                const auto *data = data_ + pos_;
                auto mask = std::uint64_t{spaces(data)} | (std::uint64_t{spaces(data + 32)} << 32);
                if (!(mask & 1) && !(mask & (mask >> 1)))
                {
                    unsigned start = 0;
                    do
                    {
                        const auto tail = mask & (mask - 1);
                        const auto last = tail & (tail - 1);
                        const unsigned x = std::countr_zero(mask);
                        const unsigned y = std::countr_zero(tail);
                        const unsigned z = std::countr_zero(last);
                        if (z - start > 14) return false;
                        // 4桁ずつ右詰めにし、2桁、4桁の順にまとめて3個を同時に変換する。
                        const auto &row = shuffles[shuffle_index(x - start, y - start, z - start)];
                        const auto bytes = _mm_loadu_si128(reinterpret_cast<const __m128i *>(data + start));
                        const auto perm = _mm_loadu_si128(reinterpret_cast<const __m128i *>(row.data()));
                        const auto digits = _mm_shuffle_epi8(_mm_and_si128(bytes, _mm_set1_epi8(15)), perm);
                        const auto pairs = _mm_maddubs_epi16(digits, _mm_set1_epi16(0x010a));
                        const auto values = _mm_madd_epi16(pairs, _mm_set1_epi32(0x00010064));
                        static_assert(sizeof(Query) == 12);
                        std::memcpy(&queries[j++], &values, sizeof(Query));
                        start = z + 1;
                        mask = last & (last - 1);
                    } while (start <= 48);
                    pos_ += start;
                    continue;
                }
            }
#endif
            // バッファ境界と末尾、連続する空白は1個ずつ読む。
            auto &q = queries[j++];
            if (!number(q.a) || !number(q.b) || !number(q.c)) return false;
        }
        return true;
    }
};

bool write_answers(std::span<const std::uint32_t> lengths)
{
    // 文字列は最長1000バイト。回答と改行の組は1001通り。
    struct Line
    {
        char bytes[5]{};
        unsigned char size = 0;
    };
    static constexpr auto lines = []
    {
        std::array<Line, 1001> result{};
        for (unsigned i = 0; i <= 1000; ++i)
        {
            auto &line = result[i];
            unsigned n = i;
            do
            {
                line.bytes[line.size++] = static_cast<char>('0' + n % 10);
                n /= 10;
            } while (n);
            std::reverse(line.bytes, line.bytes + line.size);
            line.bytes[line.size++] = '\n';
        }
        return result;
    }();
    constexpr std::size_t block = 1 << 16;
    char output[block + 5];
    std::size_t used = 0;
    for (const auto length : lengths)
    {
        const auto &line = lines[length];
        std::memcpy(output + used, line.bytes, 5);
        used += line.size;
        if (used >= block)
        {
            if (std::fwrite(output, 1, used, stdout) != used) return false;
            used = 0;
        }
    }
    return std::fwrite(output, 1, used, stdout) == used;
}
}

int main()
{
    unsigned q;
    char s[1001], t[1001];
    if (std::scanf("%u%1000s%1000s", &q, s, t) != 3) return 1;
    auto queries = std::make_unique_for_overwrite<Query[]>(q);
    if (!QueryInput{}.read({queries.get(), q})) return 1;
    return write_answers(sirkit::prefix_substring_lcs_batch(s, t, {queries.get(), q})) ? 0 : 1;
}
