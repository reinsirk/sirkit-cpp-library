// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Subset_Xor_Square_Range.cpp
// 参考（Verify問題）: https://yukicoder.me/problems/no/3792
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/subset_xor_square_range.md
//
// API一覧
// SubsetXorSquareRange<Bits, Mod>(values): uint32_t の列を保持する。構築時間と領域は O(1+n Bits)。
// ビット幅 Bits は 1〜32（既定 30）、値は 2^Bits 未満。Mod は正の uint32_t（既定 998244353）。
// size(), empty(), get(i): 長さ、空かどうか、添字 i の値を返す。添字は 0 始まり。各 O(1)。
// set(i, value): 添字 i の値を置き換える。O(Bits log(n+1))。
// sum_squares(l, r): [l, r) の添字の選び方ごとに XOR を 2 乗し、総和を Mod で割った余りを返す。
// 同じ値でも添字が違えば区別する。空区間の答えは 0。O(1+Bits log(n+1))。
// SKIP_RUNTIME_CHECKS を定義すると、添字、区間、値の範囲の検査を省く。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SUBSET_XOR_SQUARE_RANGE
#define SIRKIT_SUBSET_XOR_SQUARE_RANGE

template <int Bits = 30, std::uint32_t Mod = 998244353>
class SubsetXorSquareRange
{
    static_assert(1 <= Bits && Bits <= 32);
    static_assert(Mod != 0);
    static constexpr auto kAll = std::numeric_limits<std::uint32_t>::max() >> (32 - Bits);

    // 0 行目に区間の OR、第 j 行の下位 j ビットに「どこかで第 j ビットと値が異なる位置」を記録する。
    // 9・17・25 ビットでは第 1 行の 1 ビットを 0 行目の最上位に格納し、第 2 行以降を 1 行ずらす。
    // 残りの行数は 8 の倍数に切り上げ、余分な行の係数は 0 とする。
    static constexpr bool kPacked = Bits > 8 && Bits % 8 == 1;
    static constexpr int kRows = Bits == 1 ? 1 : (Bits - kPacked + 7) / 8 * 8;
    using Word = std::conditional_t<(Bits == 1 || Bits > 16), std::uint32_t,
                                    std::conditional_t<(Bits <= 8), std::uint8_t, std::uint16_t>>;
    static constexpr auto kAlignment = Bits > 9 ? 32 : (Bits == 9 ? 16 : alignof(Word));
    struct alignas(kAlignment) Columns : std::array<Word, kRows>
    {
    };
    static constexpr int kFlag = std::numeric_limits<Word>::digits - 1;
    static constexpr auto kMasks = []
    {
        Columns masks{};
        for (int j = 1 + kPacked; j < Bits; ++j)
        {
            masks[j - kPacked] = static_cast<Word>(std::uint32_t{1} << j);
        }
        return masks;
    }();

    // 幅が広いときは 4 要素ごとにまとめ、各要素の全行を木の葉に持つのを避ける。
    static constexpr std::size_t kBlock = Bits <= 16 ? 1 : 4;
    std::vector<std::uint32_t> values_;
    std::vector<Columns> tree_;
    std::vector<std::uint32_t> two_powers_;

    static Columns join(const Columns &a, const Columns &b)
    {
        Columns c;
        for (int j = 0; j < kRows; ++j)
        {
            c[j] = a[j] | b[j];
        }
        return c;
    }

    static constexpr std::uint32_t encode(std::uint32_t v)
    {
        if constexpr (kPacked)
        {
            v |= ((v ^ (v >> 1)) & 1U) << kFlag;
        }
        return v;
    }

    static constexpr void append(Columns &c, std::uint32_t v)
    {
        // 第 j ビットが 1 なら v を反転する。第 j ビットと値が異なる位置に 1 が立つ。
        const auto w = static_cast<Word>(v);
        for (int j = 0; j < kRows; ++j)
        {
            c[j] |= static_cast<Word>((w & kMasks[j]) ? ~w : w);
        }
    }

    static Columns singleton(std::uint32_t v)
    {
        if constexpr (Bits <= 9)
        {
            static constexpr auto table = []
            {
                std::array<Columns, 1U << Bits> result{};
                for (std::size_t i = 0; i < result.size(); ++i)
                {
                    append(result[i], encode(static_cast<std::uint32_t>(i)));
                }
                return result;
            }();
            return table[v];
        }
        else
        {
            // 上下のバイトを別々に表引きして、どの行で反転するかを決める。
            static constexpr auto masks = []
            {
                std::array<std::array<Word, 8>, 256> result{};
                for (std::size_t byte = 0; byte < 256; ++byte)
                {
                    for (int j = 0; j < 8; ++j)
                    {
                        if ((byte >> j) & 1U)
                        {
                            result[byte][j] = std::numeric_limits<Word>::max();
                        }
                    }
                }
                return result;
            }();
            Columns c;
            for (int i = 0; i < kRows; i += 8)
            {
                // 0 行目は反転せず、v 自身を残す。
                const auto &a = masks[((v & ~1U) >> i) & 255U];
                for (int j = 0; j < 8; ++j)
                {
                    c[i + j] = static_cast<Word>(v ^ a[j]);
                }
            }
            return c;
        }
    }

    // 長さ 3 以下なら非空の部分集合は高々 7 個。30 ビット以下なら 7 個分を足してから余りを取れる。
    static std::uint64_t term(std::uint32_t v)
    {
        if constexpr (Bits <= 30)
        {
            return std::uint64_t{v} * v;
        }
        else
        {
            return square(v);
        }
    }

    static std::uint32_t square(std::uint32_t v)
    {
        return static_cast<std::uint32_t>(std::uint64_t{v} * v % Mod);
    }

    // K = 2^Bits - 1 とし、X^2 = K*X - X*(K-X) と分ける。
    // 各桁が 1 の回数も、2 桁が異なる回数も、0 回か全体の半数。
    // 2^(m-1) をくくると、K と区間 OR の積から、異なる桁の組 i < j ごとに 2^(i+j) を引けばよい。
    static std::uint32_t factor(const Columns &c)
    {
        std::uint64_t diff = kPacked ? 2U * (static_cast<std::uint32_t>(c[0]) >> kFlag) : 0;
        for (int j = 0; j < kRows; ++j)
        {
            const std::uint32_t w = kMasks[j];
            diff += std::uint64_t{c[j] & (w - 1U)} * w;
        }
        return static_cast<std::uint32_t>((std::uint64_t{c[0] & kAll} * kAll - diff) % Mod);
    }

#ifndef SKIP_RUNTIME_CHECKS
    static void check_value(std::uint32_t value)
    {
        if (value > kAll)
        {
            throw std::invalid_argument("SubsetXorSquareRange: value outside configured bit width");
        }
    }
#endif

    [[nodiscard]] std::size_t blocks() const noexcept
    {
        return tree_.size() / 2;
    }

    [[nodiscard]] std::uint32_t value_at(std::size_t i) const
    {
        if constexpr (kBlock == 1)
        {
            return tree_[i + blocks()][0] & kAll;
        }
        else
        {
            return values_[i] & kAll;
        }
    }

    [[nodiscard]] Columns block(std::size_t index) const
    {
        const auto i = index * kBlock;
        Columns result;
        const auto a = values_[i], b = values_[i + 1], c = values_[i + 2], d = values_[i + 3];

        for (int j = 0; j < kRows; ++j)
        {
            const auto w = kMasks[j];
            result[j] = (a & w ? ~a : a) | (b & w ? ~b : b) | (c & w ? ~c : c) | (d & w ? ~d : d);
        }
        return result;
    }

    [[nodiscard]] std::uint32_t range_factor(std::size_t l, std::size_t r) const
    {
        if (l == 0 && r == size())
        {
            if (!tree_[1][0])
            {
                return 0;
            }
            return factor(tree_[1]);
        }
        if constexpr (Bits > 8)
        {
            if (r - l <= 6)
            {
                // 既に現れた桁の全てが同時に立つか、どれも立たないとき、
                // 同じ要素で初めて立った桁はその後も同じ列になる。
                std::uint32_t active = 0;
                bool simple = true;
                std::uint64_t total = 0;
                for (auto i = l; i < r; ++i)
                {
                    const auto v = value_at(i);
                    const auto novel = v & ~active;
                    const auto overlap = v & active;
                    simple &= (overlap == 0) | (overlap == active);
                    active |= v;
                    // 新しい組の 2 乗と、それまでの各組との積を足す。
                    total += std::uint64_t{novel} * active;
                }
                if (simple)
                {
                    return static_cast<std::uint32_t>(total % Mod);
                }
                if constexpr (kBlock > 1)
                {
                    Columns c{};
                    for (std::size_t i = 0; i < 4; ++i)
                    {
                        append(c, values_[l + i]);
                    }
                    if (r - l > 4)
                    {
                        append(c, values_[l + 4]);
                    }
                    if (r - l > 5)
                    {
                        append(c, values_[l + 5]);
                    }
                    return factor(c);
                }
            }
        }
        if (!tree_[1][0])
        {
            return 0;
        }
        const auto a = (l + kBlock - 1) / kBlock, b = r / kBlock;
        auto x = blocks() + a, y = blocks() + b;
        // 長さが 2*kBlock-1 以上なら、必ず1ブロック以上を含む。
        // 完全に含まれる節点の値が根と同じなら、木の中の他の要素を加えても OR は変わらない。
        const auto width = std::bit_floor((y - x + 1) / 2);
        const auto inside = (x + width - 1) >> std::countr_zero(width);
        if (tree_[inside] == tree_[1])
        {
            return factor(tree_[1]);
        }
        Columns c;
        c.fill(0);
        for (; x < y; x /= 2, y /= 2)
        {
            if (x & 1U)
            {
                c = join(c, tree_[x++]);
            }
            if (y & 1U)
            {
                c = join(c, tree_[--y]);
            }
        }
        if constexpr (kBlock > 1)
        {
            for (; l < a * kBlock; ++l)
            {
                append(c, values_[l]);
            }
            for (; r > b * kBlock; --r)
            {
                append(c, values_[r - 1]);
            }
        }
        return factor(c);
    }

public:
    // 末尾のブロックを埋める 0 はどの行の OR にも影響しない。
    explicit SubsetXorSquareRange(std::span<const std::uint32_t> values)
        : values_(kBlock == 1 ? 0 : ((values.size() + kBlock - 1) / kBlock) * kBlock),
          tree_(values.size() < kBlock ? 0 : 2 * ((values.size() + kBlock - 1) / kBlock)),
          two_powers_(values.size())
    {
        std::uint32_t power = 1 % Mod;
        const auto m = blocks();
        for (std::size_t i = 0; i < values.size(); ++i)
        {
#ifndef SKIP_RUNTIME_CHECKS
            check_value(values[i]);
#endif
            if constexpr (kBlock == 1)
            {
                tree_[m + i] = singleton(values[i]);
            }
            else
            {
                values_[i] = encode(values[i]);
            }
            two_powers_[i] = power;
            const auto next = std::uint64_t{power} * 2;
            power = static_cast<std::uint32_t>(next >= Mod ? next - Mod : next);
        }
        if constexpr (kBlock > 1)
        {
            for (std::size_t i = 0; i < m; ++i)
            {
                tree_[m + i] = block(i);
            }
        }
        for (std::size_t node = m; node > 1;)
        {
            --node;
            tree_[node] = join(tree_[2 * node], tree_[2 * node + 1]);
        }
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return two_powers_.size();
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return two_powers_.empty();
    }

    [[nodiscard]] std::uint32_t get(std::size_t index) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (index >= size())
        {
            throw std::out_of_range("SubsetXorSquareRange::get");
        }
#endif
        return value_at(index);
    }

    void set(std::size_t index, std::uint32_t value)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (index >= size())
        {
            throw std::out_of_range("SubsetXorSquareRange::set");
        }
        check_value(value);
#endif
        auto node = blocks() + index / kBlock;
        if constexpr (kBlock == 1)
        {
            if constexpr (Bits > 8)
            {
                if (size() <= 3)
                {
                    // 短い列は照会時に各値を直接読むため、葉の 0 行目だけを更新する。
                    tree_[node][0] = static_cast<Word>(value);
                    return;
                }
            }
            if constexpr (Bits <= 8)
            {
                // 行が少ないときは直前の結果を手元に残し、兄弟の値だけを読む。
                auto c = singleton(value);
                tree_[node] = c;
                while (node > 1)
                {
                    c = join(c, tree_[node ^ 1U]);
                    node /= 2;
                    tree_[node] = c;
                }
            }
            else
            {
                tree_[node] = singleton(value);
            }
        }
        else
        {
            value = encode(value);
            if (values_[index] == value)
            {
                return;
            }
            values_[index] = value;
            // 列全体が 4 要素に満たないときは、元の値だけで照会に答える。
            if (tree_.empty())
            {
                return;
            }
            tree_[node] = block(index / kBlock);
        }
        if constexpr (Bits > 8)
        {
            while (node > 1)
            {
                node /= 2;
                tree_[node] = join(tree_[2 * node], tree_[2 * node + 1]);
            }
        }
    }

    [[nodiscard]] std::uint32_t sum_squares(std::size_t left, std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size())
        {
            throw std::out_of_range("SubsetXorSquareRange::sum_squares");
        }
#endif
        const auto length = right - left;
        if (length == 0)
        {
            return 0;
        }
        if (length == 1)
        {
            return square(value_at(left));
        }
        if (length == 2)
        {
            const auto a = value_at(left), b = value_at(left + 1);
            return static_cast<std::uint32_t>((term(a) + term(b) + term(a ^ b)) % Mod);
        }
        if constexpr (Bits > 8)
        {
            if (length == 3)
            {
                const auto a = value_at(left), b = value_at(left + 1), c = value_at(left + 2);
                return static_cast<std::uint32_t>((term(a) + term(b) + term(c) + term(a ^ b) + term(b ^ c) + term(c ^ a) + term(a ^ b ^ c)) % Mod);
            }
        }
        return static_cast<std::uint32_t>(std::uint64_t{range_factor(left, right)} * two_powers_[length - 1] % Mod);
    }
};
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
