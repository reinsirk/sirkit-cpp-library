// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: String/Balanced_Pivot_Subsequence.cpp
// 参考（照会の用途）: https://atcoder.jp/contests/abc381/tasks/abc381_e
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/balanced_pivot_subsequence.md
//
// API一覧
// BalancedPivotSubsequenceIndex(text,left,middle,right): 3バイトを指定し、固定文字列をO(n+1)時間・領域で前処理。
// size(): 元の文字列のバイト数、O(1)。コピーは独立し、移動元は空になる。
// query(l,r): 半開区間[l,r)でleft^k,middle,right^kとなる最長部分列の中央位置とk。中央がなければnullopt。
// queryはO(1)時間。同点なら最小の中央位置を返す。指定3バイトが重なってもよい。
// BalancedPivotSubsequenceResultのpivotは元の0始まり位置、pairsは両側それぞれの個数。length(): 2*pairs+1、O(1)。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_BALANCED_PIVOT_SUBSEQUENCE_DEFINED
#define SIRKIT_BALANCED_PIVOT_SUBSEQUENCE_DEFINED

struct BalancedPivotSubsequenceResult
{
    std::size_t pivot;
    std::size_t pairs;

    [[nodiscard]] std::size_t length() const noexcept
    {
        return pairs * 2 + 1;
    }
};

class BalancedPivotSubsequenceIndex
{
    struct Rank
    {
        std::uint64_t mask = 0;
        std::size_t count = 0;

        // この語の先頭より前の個数と、語の中で i より前の個数を足す。
        std::size_t before(std::size_t i) const noexcept
        {
            const auto prefix = (std::uint64_t{1} << (i % 64)) - 1;
            // 左右の文字が連続する区間では、popcount 命令がなくても長さをそのまま使える。
            const auto active = mask & prefix;
            return count + (active == prefix ? i % 64 : std::popcount(active));
        }
    };

    struct Block
    {
        Rank left, right;
        std::uint64_t middle = 0;
        std::size_t next = 0; // 次の語以降で最初の中央。なければ n_。
    };

    std::size_t n_ = 0;
    std::vector<Block> blocks_;
    std::vector<Rank> steps_;
    std::vector<std::size_t> pivots_;

    // 8 バイトのうち key に等しい位置を下位から 1 ビットずつ並べる。
    static std::uint64_t matches(std::uint64_t word, char key) noexcept
    {
        constexpr std::uint64_t ones = 0x0101010101010101ULL;
        constexpr auto low = ones * 127;
        const auto x = word ^ (ones * static_cast<unsigned char>(key));
        // 下位 7 ビットに 127 を足すと非零のときだけ最上位ビットが立つ。
        const auto high = ~(((x & low) + low) | x) & ~low;
        // 各バイトの 1 を積の最上位バイトの異なる位置に集める。
        return ((high >> 7) * 0x0102040810204080ULL) >> 56;
    }

    void build_masks(std::string_view text, char left, char middle, char right)
    {
        blocks_.resize(n_ / 64 + 1);
        std::size_t i = 0;
        if constexpr (std::endian::native == std::endian::little && sizeof(std::uint64_t) == 8)
        {
            for (; n_ - i >= 8; i += 8)
            {
                std::uint64_t word;
                std::memcpy(&word, text.data() + i, 8);
                auto &block = blocks_[i / 64];
                block.left.mask |= matches(word, left) << (i % 64);
                block.right.mask |= matches(word, right) << (i % 64);
                block.middle |= matches(word, middle) << (i % 64);
            }
        }
        for (; i < n_; ++i)
        {
            auto &block = blocks_[i / 64];
            block.left.mask |= std::uint64_t{text[i] == left} << (i % 64);
            block.right.mask |= std::uint64_t{text[i] == right} << (i % 64);
            block.middle |= std::uint64_t{text[i] == middle} << (i % 64);
        }
    }

    // 1 始まりの k 番目の左文字より後にある最初の中央を p(k) とする。
    // 右文字の接頭辞個数を R として、k + R(p(k)+1) - 1 に印を付ける。
    // 連続する 1〜64 個の k が同じ p に対応するときは一括で処理できる。
    void append(std::size_t p, int count)
    {
        const auto first = pivots_.size() + blocks_[(p + 1) / 64].right.before(p + 1);
        if (count == 1)
        {
            steps_[first / 64].mask |= std::uint64_t{1} << (first % 64);
            pivots_.push_back(p);
            return;
        }
        const auto end = first + count;
        const auto mask = ~std::uint64_t{0} >> (64 - count);
        steps_[first / 64].mask |= mask << (first % 64);
        if (first / 64 != end / 64)
        {
            steps_[end / 64].mask |= (std::uint64_t{1} << (end % 64)) - 1;
        }
        pivots_.resize(pivots_.size() + count, p);
    }

    void build_steps()
    {
        for (std::size_t i = 0; i < blocks_.size(); ++i)
        {
            const auto &block = blocks_[i];
            auto bits = block.left.mask;
            while (bits)
            {
                // 最初の左文字より後に残る中央。なければ次の語以降を使う。
                const auto middle = block.middle & ~(bits ^ (bits - 1));
                const auto p = middle ? i * 64 + std::countr_zero(middle) : block.next;
                if (p == n_)
                {
                    break;
                }
                // p より前の左文字はすべて p に対応する。middle が 0 なら語末まで。
                const auto group = bits & ((middle & -middle) - 1);
                append(p, std::popcount(group));
                bits ^= group;
            }
        }
        std::size_t count = 0;
        for (auto &step : steps_)
        {
            step.count = count;
            count += std::popcount(step.mask);
        }
    }

    void swap(BalancedPivotSubsequenceIndex &other) noexcept
    {
        std::swap(n_, other.n_);
        blocks_.swap(other.blocks_);
        steps_.swap(other.steps_);
        pivots_.swap(other.pivots_);
    }

public:
    BalancedPivotSubsequenceIndex(std::string_view text, char left, char middle, char right)
        : n_(text.size())
    {
        if (text.find(middle) == std::string_view::npos)
        {
            return;
        }
        build_masks(text, left, middle, right);
        std::size_t a = 0, b = 0;
        for (auto &block : blocks_)
        {
            block.left.count = a;
            block.right.count = b;
            a += std::popcount(block.left.mask);
            b += std::popcount(block.right.mask);
        }
        std::size_t next = n_;
        for (auto i = blocks_.size(); i-- > 0;)
        {
            blocks_[i].next = next;
            if (blocks_[i].middle)
            {
                next = i * 64 + std::countr_zero(blocks_[i].middle);
            }
        }
        // 左右が同じ文字でも、a 個の位置を確保できれば a + b は size_t に収まる。
        pivots_.reserve(a);
        steps_.resize((a + b) / 64 + 1);
        // 一方の文字がなければ、どの区間でも両側から 1 個以上は取れない。
        if (a && b)
        {
            build_steps();
        }
    }

    BalancedPivotSubsequenceIndex(const BalancedPivotSubsequenceIndex &) = default;

    BalancedPivotSubsequenceIndex(BalancedPivotSubsequenceIndex &&other) noexcept
    {
        swap(other);
    }

    BalancedPivotSubsequenceIndex &operator=(BalancedPivotSubsequenceIndex other) noexcept
    {
        swap(other);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return n_;
    }

#if defined(__GNUC__) && !defined(__clang__)
    // GCC 15 で結果を optional の配列に代入する場合を考慮し、インライン化を避ける。
    // nullopt の一時領域で異なる幅の書き込みと読み出しが続くと遅くなる。
    [[gnu::noinline]]
#endif
    [[nodiscard]] std::optional<BalancedPivotSubsequenceResult> query(std::size_t left, std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size())
        {
            throw std::out_of_range("BalancedPivotSubsequenceIndex: invalid range");
        }
#endif
        if (blocks_.empty())
        {
            return std::nullopt;
        }
        const auto &block = blocks_[left / 64];
        const auto bits = block.middle >> (left % 64);
        const auto first = bits ? left + std::countr_zero(bits) : block.next;
        if (first >= right)
        {
            return std::nullopt;
        }

        // k + R(p(k)+1) <= L(left) + R(right) の最大の k を、印の個数から得る。
        const auto count = block.left.before(left);
        const auto t = count + blocks_[right / 64].right.before(right);
        const auto k = steps_[t / 64].before(t);
        if (k > count)
        {
            return BalancedPivotSubsequenceResult{pivots_[k - 1], k - count};
        }
        return BalancedPivotSubsequenceResult{first, 0};
    }
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
