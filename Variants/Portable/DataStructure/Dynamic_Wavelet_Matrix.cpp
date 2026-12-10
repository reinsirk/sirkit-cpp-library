// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Dynamic_Wavelet_Matrix.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dynamic_wavelet_matrix.md
//
// API一覧
// DynamicWaveletMatrix: std::vectorを渡して要素型を推論できる。
// DynamicWaveletMatrix<T,Bits>(values = {}[, seed]): 符号なし整数列の構築。O(Bits * (n+1))。第2引数は互換性のため受け付ける。
// size()/empty(): 長さ・空判定。O(1)。
// access(i)/insert(i,x)/erase(i)/set(i,x): i番目の取得・直前への挿入・削除・置換。eraseは削除した値を返す。
// kth_smallest(l,r,k): [l,r)で小さい方からk番目の値。添字と順位は0始まり。
// count(l,r,x)/count_less(l,r,x): [l,r)のうちxに等しい・x未満の要素数。
// 値は下位Bitsビットに収める。検索値には型Tの全域を指定できる。
// 各更新・検索は償却O(Bits * log(n+2))。nは列の長さ。領域O(Bits * (1 + 最大長/64))ワード。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
#include <immintrin.h>
#endif


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DYNAMIC_WAVELET_MATRIX_DEFINED
#define SIRKIT_DYNAMIC_WAVELET_MATRIX_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{

inline std::size_t NextWaveletBitTreeCapacity(std::size_t size, std::size_t extra, std::size_t limit)
{
    const auto available = limit - size;
    if (extra > available)
    {
        throw std::length_error("wavelet bit tree capacity");
    }
    return size + std::max(extra, std::min(size, available));
}

class WaveletDynamicBits
{
    using Index = std::size_t;
    static constexpr int kWords = 64;
    using Words = std::array<std::uint64_t, kWords>;

    struct Payload
    {
        Words words;
        std::array<std::uint16_t, kWords + 1> prefix{};

        Payload(const Words &data, int width) noexcept : words(data)
        {
            ResetPrefix(0, width);
        }

        void ResetPrefix(int first_word, int width) noexcept
        {
            for (int i = first_word; i < width / 64; ++i)
            {
                prefix[i + 1] = static_cast<std::uint16_t>(prefix[i] + CountBits(words[i]));
            }
        }

        [[nodiscard]] int Rank(int length) const noexcept
        {
            const int word = length / 64;
            const int offset = length % 64;
            return prefix[word] + (offset == 0 ? 0 : CountBits(words[word] & Mask(offset)));
        }
    };

    static std::uint64_t Mask(int width)
    {
        if (width == 64)
        {
            return ~std::uint64_t{0};
        }
        return (std::uint64_t{1} << width) - 1;
    }

    static int CountBits(std::uint64_t bits)
    {
        // The arithmetic form can be inlined when the target has no popcount instruction.
        bits -= (bits >> 1) & UINT64_C(0x5555555555555555);
        bits = (bits & UINT64_C(0x3333333333333333)) + ((bits >> 2) & UINT64_C(0x3333333333333333));
        bits = (bits + (bits >> 4)) & UINT64_C(0x0f0f0f0f0f0f0f0f);
        return static_cast<int>((bits * UINT64_C(0x0101010101010101)) >> 56);
    }

    static bool GetBit(const Words & words, int offset) noexcept
    {
        return (words[offset / 64] >> (offset % 64)) & 1U;
    }

    static void SetBit(Words &words, int offset, bool value) noexcept
    {
        auto &word = words[offset / 64];
        const auto mask = std::uint64_t{1} << (offset % 64);
        word = (word & ~mask) | (std::uint64_t{value} << (offset % 64));
    }

    static void InsertBit(Words &words, int offset, int before_width, bool value)
    {
        const int from = offset / 64;
        const int last = before_width / 64;
        for (int i = last; i > from; --i)
        {
            words[i] = (words[i] << 1) | (words[i - 1] >> 63);
        }
        const auto lower = Mask(offset % 64);
        auto &word = words[from];
        word = (word & lower) | (std::uint64_t{value} << (offset % 64)) | ((word & ~lower) << 1);
    }

    static void EraseBit(Words &words, int offset, int before_width) noexcept
    {
        const int first = offset / 64;
        const int last = (before_width - 1) / 64;
        const auto mask = Mask(offset % 64);
        auto &word = words[first];
        word = (word & mask) | ((word >> 1) & ~mask);
        for (int i = first; i < last; ++i)
        {
            words[i] |= words[i + 1] << 63;
            words[i + 1] >>= 1;
        }
    }

    static std::uint64_t ReadWord(const Words &words, int offset) noexcept
    {
        const auto word = offset / 64;
        const auto shift = offset % 64;
        auto result = words[word] >> shift;
        if (shift != 0 && word + 1 < kWords)
        {
            result |= words[word + 1] << (64 - shift);
        }
        return result;
    }

    static Words Slice(const Words &a, int width_a, const Words &b, int begin, int length) noexcept
    {
        Words result{};
        for (int i = 0; i < length; i += 64)
        {
            const auto from = begin + i;
            auto word = from < width_a ? ReadWord(a, from) : ReadWord(b, from - width_a);
            if (from < width_a && width_a - from < 64)
            {
                const auto count = width_a - from;
                word = (word & Mask(count)) | (b[0] << count);
            }
            result[i / 64] = word & Mask(std::min(64, length - i));
        }
        return result;
    }

    static constexpr int kWidth = 64 * kWords;
    static constexpr int kLeafMin = kWidth / 4;
    static constexpr int kFanout = 12;
    static constexpr int kChildMin = kFanout / 2;

    struct Leaf
    {
        Payload payload;
        int width, ones;
    };

    // 子の順序を保ち、子の境界ごとの全長と1の個数を保存する。
    struct Branch
    {
        std::array<Index, kFanout + 1> child{};
        std::array<Index, kFanout + 2> end{}, prefix{};
        int count = 0;

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
        [[gnu::target("avx2")]]
        int slot_avx2(Index position) const
        {
            // 累積長と位置を符号なしで比較する。最初に位置を超えた子を選ぶ。
            const auto sign = _mm256_set1_epi64x(std::numeric_limits<std::int64_t>::min());
            const auto key = _mm256_xor_si256(sign, _mm256_set1_epi64x(static_cast<std::int64_t>(position)));
            unsigned above = 0;
            for (int i = 0; i < kFanout; i += 4)
            {
                const auto data = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(end.data() + i + 1));
                const auto cmp = _mm256_cmpgt_epi64(_mm256_xor_si256(data, sign), key);
                above |= static_cast<unsigned>(_mm256_movemask_pd(_mm256_castsi256_pd(cmp))) << i;
            }
            return std::min(static_cast<int>(std::countr_zero(above)), count - 1);
        }

#endif

        int slot(Index position) const
        {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
            if (__builtin_cpu_supports("avx2"))
            {
                return slot_avx2(position);
            }
#endif
            int before = 0;
            for (int i = 1; i <= kFanout; ++i)
            {
                before += position >= end[i];
            }
            return std::min(before, count - 1);
        }

    };

    std::vector<Leaf> leaves_;
    std::vector<Branch> branches_;
    Index root_ = 0, free_leaf_ = 0, free_branch_ = 0;
    // 解放した葉の先頭語と、枝の先頭の子番号を空きリストに使う。
    Index open_leaves_ = 0, open_branches_ = 0;
    unsigned height_ = 0;

    template <class U>
    static void reserve_room(std::vector<U> &pool, Index extra)
    {
        if (extra > pool.capacity() - pool.size())
        {
            pool.reserve(NextWaveletBitTreeCapacity(pool.size(), extra, pool.max_size()));
        }
    }

    Index make_leaf(const Words &words, int width)
    {
        Payload payload(words, width);
        const int ones = payload.Rank(width);
        if (free_leaf_ == 0)
        {
            leaves_.push_back({payload, width, ones});
            return leaves_.size();
        }
        const Index id = free_leaf_;
        Leaf &slot = leaves_[id - 1];
        free_leaf_ = slot.payload.words[0];
        --open_leaves_;
        slot = Leaf{payload, width, ones};
        return id;
    }

    Index make_branch(std::span<const Index> children, unsigned depth)
    {
        Branch node;
        node.count = static_cast<int>(children.size());
        std::copy(children.begin(), children.end(), node.child.begin());
        rebuild(node, depth);
        if (free_branch_ == 0)
        {
            branches_.push_back(node);
            return branches_.size();
        }
        const Index id = free_branch_;
        Branch &slot = branches_[id - 1];
        free_branch_ = slot.child[0];
        --open_branches_;
        slot = node;
        return id;
    }

    void release_leaf(Index id)
    {
        leaves_[id - 1].payload.words[0] = free_leaf_;
        free_leaf_ = id;
        ++open_leaves_;
    }

    void release_branch(Index id)
    {
        branches_[id - 1].child[0] = free_branch_;
        free_branch_ = id;
        ++open_branches_;
    }

    std::pair<Index, Index> totals(Index id, unsigned depth) const
    {
        if (depth == 0)
        {
            const auto &leaf = leaves_[id - 1];
            return {static_cast<Index>(leaf.width), static_cast<Index>(leaf.ones)};
        }
        const auto &node = branches_[id - 1];
        return {node.end[node.count], node.prefix[node.count]};
    }

    void rebuild(Branch &node, unsigned depth, int from = 0)
    {
        for (int i = from; i < node.count; ++i)
        {
            const auto [width, ones] = totals(node.child[i], depth - 1);
            node.end[i + 1] = node.end[i] + width;
            node.prefix[i + 1] = node.prefix[i] + ones;
        }
        std::fill(node.end.begin() + node.count + 1, node.end.end(), std::numeric_limits<Index>::max());
    }

    static void add_suffix(Branch &node, int slot, Index length_delta, Index bit_delta)
    {
        for (int i = slot + 1; i <= node.count; ++i)
        {
            node.end[i] += length_delta;
            node.prefix[i] += bit_delta;
        }
    }

    Index insert_into(Index id, unsigned depth, Index position, bool value, Index &rank)
    {
        if (depth == 0)
        {
            auto &leaf = leaves_[id - 1];
            const int offset = static_cast<int>(position);
            rank += leaf.payload.Rank(offset);
            if (leaf.width == kWidth)
            {
                Words lower{}, upper{};
                std::copy_n(leaf.payload.words.begin(), kWords / 2, lower.begin());
                std::copy_n(leaf.payload.words.begin() + kWords / 2, kWords / 2, upper.begin());
                const bool first = offset < kWidth / 2;
                if (first)
                {
                    InsertBit(lower, offset, kWidth / 2, value);
                }
                else
                {
                    InsertBit(upper, offset - kWidth / 2, kWidth / 2, value);
                }
                leaf.width = kWidth / 2 + first;
                leaf.payload = Payload(lower, leaf.width);
                leaf.ones = leaf.payload.Rank(leaf.width);
                return make_leaf(upper, kWidth / 2 + !first);
            }
            InsertBit(leaf.payload.words, offset, leaf.width, value);
            ++leaf.width;
            leaf.payload.ResetPrefix(offset / 64, leaf.width);
            leaf.ones += value;
            return 0;
        }
        auto &node = branches_[id - 1];
        const int slot = node.slot(position);
        rank += node.prefix[slot];
        const auto sibling = insert_into(node.child[slot], depth - 1, position - node.end[slot], value, rank);
        if (sibling == 0)
        {
            add_suffix(node, slot, 1, value);
            return 0;
        }
        std::move_backward(node.child.begin() + slot + 1, node.child.begin() + node.count,
                           node.child.begin() + node.count + 1);
        node.child[slot + 1] = sibling;
        if (++node.count <= kFanout)
        {
            rebuild(node, depth, slot);
            return 0;
        }
        node.count = kChildMin;
        rebuild(node, depth, std::min(slot, kChildMin));
        return make_branch(std::span(node.child).subspan(kChildMin), depth);
    }

    // 隣の子と合わせて入るなら結合し、入らないならほぼ等分する。
    void fix_child(Branch &parent, int at, unsigned depth)
    {
        const int first = std::min(at, parent.count - 2);
        const Index left = parent.child[first], right = parent.child[first + 1];
        bool merged;
        if (depth == 0)
        {
            auto &a = leaves_[left - 1];
            auto &b = leaves_[right - 1];
            const int sum = a.width + b.width;
            merged = sum <= kWidth;
            const int split = merged ? sum : sum / 2;
            auto lower = Slice(a.payload.words, a.width, b.payload.words, 0, split);
            if (!merged)
            {
                b.payload = Payload(Slice(a.payload.words, a.width, b.payload.words, split, sum - split), sum - split);
                b.width = sum - split;
                b.ones = b.payload.Rank(b.width);
            }
            a.payload = Payload(lower, split);
            a.width = split;
            a.ones = a.payload.Rank(split);
            if (merged)
            {
                release_leaf(right);
            }
        }
        else
        {
            auto &a = branches_[left - 1];
            auto &b = branches_[right - 1];
            std::array<Index, 2 * kFanout> joined;
            std::copy_n(a.child.begin(), a.count, joined.begin());
            std::copy_n(b.child.begin(), b.count, joined.begin() + a.count);
            const int sum = a.count + b.count;
            merged = sum <= kFanout;
            a.count = merged ? sum : sum / 2;
            std::copy_n(joined.begin(), a.count, a.child.begin());
            rebuild(a, depth);
            if (merged)
            {
                release_branch(right);
            }
            else
            {
                b.count = sum - a.count;
                std::copy_n(joined.begin() + a.count, b.count, b.child.begin());
                rebuild(b, depth);
            }
        }
        if (merged)
        {
            std::move(parent.child.begin() + first + 2, parent.child.begin() + parent.count,
                      parent.child.begin() + first + 1);
            --parent.count;
        }
        rebuild(parent, depth + 1, first);
    }

    bool erase_from(Index id, unsigned depth, Index position, Index &rank, bool &value)
    {
        if (depth == 0)
        {
            auto &leaf = leaves_[id - 1];
            const auto offset = static_cast<int>(position);
            rank += leaf.payload.Rank(offset);
            value = GetBit(leaf.payload.words, offset);
            EraseBit(leaf.payload.words, offset, leaf.width);
            --leaf.width;
            leaf.payload.ResetPrefix(offset / 64, leaf.width);
            leaf.ones -= value;
            return leaf.width < kLeafMin;
        }
        auto &node = branches_[id - 1];
        const int slot = node.slot(position);
        rank += node.prefix[slot];
        if (erase_from(node.child[slot], depth - 1, position - node.end[slot], rank, value))
        {
            fix_child(node, slot, depth - 1);
        }
        else
        {
            add_suffix(node, slot, Index{0} - 1, Index{0} - value);
        }
        return node.count < kChildMin;
    }

    Index rank_from(Index id, unsigned depth, Index position, Index value) const
    {
        for (; depth; --depth)
        {
            const Branch &branch = branches_[id - 1];
            const int slot = branch.slot(position);
            position -= branch.end[slot];
            value += branch.prefix[slot];
            id = branch.child[slot];
        }
        return value + leaves_[id - 1].payload.Rank(static_cast<int>(position));
    }

public:
    struct Location
    {
        Index rank;
        bool bit;
    };

    Location Locate(Index position) const
    {
        auto id = root_;
        Index rank = 0;
        for (auto height = height_; height; --height)
        {
            const Branch &branch = branches_[id - 1];
            const int slot = branch.slot(position);
            position -= branch.end[slot];
            rank += branch.prefix[slot];
            id = branch.child[slot];
        }
        const auto &bits = leaves_[id - 1].payload;
        const int offset = static_cast<int>(position);
        return {rank + bits.Rank(offset), GetBit(bits.words, offset)};
    }

    // 両端が同じ子へ進む間は、子の探索と累積個数の加算を共有する。
    std::pair<Index, Index> RankPair(Index first, Index last) const
    {
        auto id = root_;
        auto depth = height_;
        Index rank = 0;
        for (; depth; --depth)
        {
            const Branch &branch = branches_[id - 1];
            const int slot = branch.slot(first);
            if (last >= branch.end[slot + 1])
            {
                return {rank_from(branch.child[slot], depth - 1, first - branch.end[slot], rank + branch.prefix[slot]),
                        rank_from(id, depth, last, rank)};
            }
            first -= branch.end[slot];
            last -= branch.end[slot];
            rank += branch.prefix[slot];
            id = branch.child[slot];
        }
        const auto &bits = leaves_[id - 1].payload;
        return {rank + bits.Rank(static_cast<int>(first)), rank + bits.Rank(static_cast<int>(last))};
    }

    Index size() const
    {
        return root_ == 0 ? 0 : totals(root_, height_).first;
    }

    Index zeroes() const
    {
        if (root_ == 0)
        {
            return 0;
        }
        const auto [length, ones] = totals(root_, height_);
        return length - ones;
    }

    void Build(Index length, auto bit_at)
    {
        if (length == 0)
        {
            return;
        }
        constexpr int build_width = kWidth * 3 / 4;
        leaves_.reserve(length / build_width + (length % build_width != 0));
        std::vector<Index> children;
        children.reserve(leaves_.capacity());
        for (Index first = 0; first < length;)
        {
            const int width = static_cast<int>(std::min<Index>(length - first, build_width));
            Words bits{};
            for (int i = 0; i < width; ++i)
            {
                bits[i / 64] |= std::uint64_t{bit_at(first + i) != 0} << (i % 64);
            }
            children.push_back(make_leaf(bits, width));
            first += width;
        }
        while (children.size() > 1)
        {
            ++height_;
            const Index groups = (children.size() - 1) / kFanout + 1;
            Index first = 0;
            for (Index i = 0; i < groups; ++i)
            {
                const Index width = children.size() / groups + (i < children.size() % groups);
                children[i] = make_branch(std::span(children).subspan(first, width), height_);
                first += width;
            }
            children.resize(groups);
        }
        root_ = children.front();
    }

    void PrepareInsert()
    {
        reserve_room(leaves_, 1 - std::min<Index>(1, open_leaves_));
        if (height_ != 0 || (root_ != 0 && leaves_[root_ - 1].width == kWidth))
        {
            const Index slots = height_ + 1;
            reserve_room(branches_, slots - std::min(slots, open_branches_));
        }
    }

    Index insert(Index position, bool value)
    {
        if (root_ == 0)
        {
            Words words{};
            words[0] = value;
            root_ = make_leaf(words, 1);
            return 0;
        }
        Index rank = 0;
        const auto sibling = insert_into(root_, height_, position, value, rank);
        if (sibling != 0)
        {
            const std::array children{root_, sibling};
            root_ = make_branch(children, ++height_);
        }
        return rank;
    }

    std::pair<Index, bool> erase(Index position)
    {
        Index rank = 0;
        bool value = false;
        erase_from(root_, height_, position, rank, value);
        if (height_ && branches_[root_ - 1].count == 1)
        {
            const auto old_root = root_;
            root_ = branches_[old_root - 1].child[0];
            release_branch(old_root);
            --height_;
        }
        return {rank, value};
    }

    std::pair<Index, bool> replace_bit(Index position, bool value)
    {
        Index id = root_, rank = 0;
        std::array<std::pair<Index, int>, std::numeric_limits<Index>::digits> path;
        for (auto depth = height_; depth; --depth)
        {
            const Branch &branch = branches_[id - 1];
            const int slot = branch.slot(position);
            path[depth - 1] = {id, slot};
            position -= branch.end[slot];
            rank += branch.prefix[slot];
            id = branch.child[slot];
        }
        auto &leaf = leaves_[id - 1];
        const auto offset = static_cast<int>(position);
        rank += leaf.payload.Rank(offset);
        const bool old = GetBit(leaf.payload.words, offset);
        const auto diff = static_cast<int>(value) - static_cast<int>(old);
        if (diff != 0)
        {
            SetBit(leaf.payload.words, offset, value);
            for (int i = offset / 64 + 1; i <= leaf.width / 64; ++i)
            {
                leaf.payload.prefix[i] = static_cast<std::uint16_t>(leaf.payload.prefix[i] + diff);
            }
            leaf.ones += diff;
            for (auto i = 0u; i < height_; ++i)
            {
                auto [node, slot] = path[i];
                add_suffix(branches_[node - 1], slot, 0, static_cast<Index>(diff));
            }
        }
        return {rank, old};
    }

};

}

template <std::unsigned_integral T = std::uint32_t, int Bits = std::numeric_limits<T>::digits>
    requires(!std::same_as<T, bool> && Bits > 0 && Bits <= std::numeric_limits<T>::digits)
class DynamicWaveletMatrix
{
    using Index = std::size_t;

public:
    explicit DynamicWaveletMatrix(
        std::span<const T> values = {},
        std::uint64_t = 0)
    {
        for (T value : values)
        {
            CheckValue(value);
        }
        if (values.size() <= kSmallSize)
        {
            std::copy(values.begin(), values.end(), small_values_.begin());
            small_size_ = values.size();
        }
        else
        {
            BuildRows(values);
            uses_rows_ = true;
        }
    }

    DynamicWaveletMatrix(const DynamicWaveletMatrix &) = default;
    DynamicWaveletMatrix(DynamicWaveletMatrix &&other) noexcept
    {
        Swap(other);
    }
    DynamicWaveletMatrix &operator=(DynamicWaveletMatrix other) noexcept
    {
        Swap(other);
        return *this;
    }

    [[nodiscard]] Index size() const
    {
        return uses_rows_ ? rows_.back().size() : small_size_;
    }

    [[nodiscard]] bool empty() const
    {
        return size() == 0;
    }

    [[nodiscard]] T access(Index position) const
    {
        CheckPosition(position);
        if (!uses_rows_)
        {
            return small_values_[position];
        }
        T value = 0;
        for (int level = Bits - 1; level >= 0; --level)
        {
            const auto &row = rows_[level];
            const auto info = row.Locate(position);
            if (info.bit)
            {
                value |= T{1} << level;
            }
            position = Map(position, info.rank, row.zeroes(), info.bit);
        }
        return value;
    }

    void insert(Index position, T value)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (position > size())
        {
            throw std::out_of_range("DynamicWaveletMatrix: insert position");
        }
#endif
        CheckValue(value);
        if (!uses_rows_)
        {
            if (small_size_ < kSmallSize)
            {
                std::move_backward(small_values_.begin() + position, small_values_.begin() + small_size_,
                                   small_values_.begin() + small_size_ + 1);
                small_values_[position] = value;
                ++small_size_;
            }
            else
            {
                std::array<T, kSmallSize + 1> expanded;
                auto where = std::copy_n(small_values_.begin(), position, expanded.begin());
                *where++ = value;
                std::copy(small_values_.begin() + position, small_values_.end(), where);
                // 行の確保が失敗した場合も、元の短い列を保つ。
                DynamicWaveletMatrix replacement(expanded);
                Swap(replacement);
            }
            return;
        }
        PrepareInsert();
        InsertValue(position, value);
    }

    T erase(Index position)
    {
        CheckPosition(position);
        if (!uses_rows_)
        {
            const auto old = small_values_[position];
            std::move(small_values_.begin() + position + 1, small_values_.begin() + small_size_,
                      small_values_.begin() + position);
            --small_size_;
            return old;
        }
        return EraseValue(position);
    }

    void set(Index position, T value)
    {
        CheckPosition(position);
        CheckValue(value);
        if (!uses_rows_)
        {
            small_values_[position] = value;
            return;
        }
        PrepareInsert();
        Index destination = position;
        for (int level = Bits - 1; level >= 0; --level)
        {
            auto &row = rows_[level];
            const bool bit = (value >> level) & T{1};
            const Index zeroes = row.zeroes();
            if (position == destination)
            {
                const auto [rank, old] = row.replace_bit(position, bit);
                position = Map(position, rank, zeroes, old);
                destination = Map(destination, rank, zeroes - !old, bit);
            }
            else
            {
                const auto [rank, old] = row.erase(position);
                position = Map(position, rank, zeroes, old);
                destination = Map(destination, row.insert(destination, bit), zeroes - !old, bit);
            }
        }
    }

    [[nodiscard]] T kth_smallest(Index first, Index last, Index k) const
    {
        CheckRange(first, last);
#ifndef SKIP_RUNTIME_CHECKS
        if (k >= last - first)
        {
            throw std::out_of_range("DynamicWaveletMatrix: rank");
        }
#endif
        if (!uses_rows_)
        {
            std::array<T, kSmallSize> work;
            auto finish = std::copy(small_values_.begin() + first, small_values_.begin() + last, work.begin());
            auto selected = work.begin() + k;
            std::nth_element(work.begin(), selected, finish);
            return *selected;
        }
        T value = 0;
        for (int level = Bits - 1; level >= 0; --level)
        {
            const auto &row = rows_[level];
            const auto [first_rank, last_rank] = row.RankPair(first, last);
            const Index zero_count = (last - last_rank) - (first - first_rank);
            const bool bit = k >= zero_count;
            if (bit)
            {
                k -= zero_count;
                value |= T{1} << level;
            }
            const auto zeroes = row.zeroes();
            first = Map(first, first_rank, zeroes, bit);
            last = Map(last, last_rank, zeroes, bit);
        }
        return value;
    }

    [[nodiscard]] Index count(Index first, Index last, T value) const
    {
        CheckRange(first, last);
        if (!Fits(value))
        {
            return 0;
        }
        if (!uses_rows_)
        {
            return static_cast<Index>(
                std::count(small_values_.begin() + first, small_values_.begin() + last, value));
        }
        for (int level = Bits - 1; level >= 0 && first != last; --level)
        {
            const auto &row = rows_[level];
            const bool bit = (value >> level) & T{1};
            const auto [first_rank, last_rank] = row.RankPair(first, last);
            const auto zeroes = row.zeroes();
            first = Map(first, first_rank, zeroes, bit);
            last = Map(last, last_rank, zeroes, bit);
        }
        return last - first;
    }

    [[nodiscard]] Index count_less(Index first, Index last, T bound) const
    {
        CheckRange(first, last);
        if (!Fits(bound))
        {
            return last - first;
        }
        if (!uses_rows_)
        {
            return static_cast<Index>(std::count_if(small_values_.begin() + first, small_values_.begin() + last,
                                                    [&](T value) { return value < bound; }));
        }
        Index count = 0;
        for (int level = Bits - 1; level >= 0 && first != last; --level)
        {
            const auto &row = rows_[level];
            const bool bit = (bound >> level) & T{1};
            const auto [first_rank, last_rank] = row.RankPair(first, last);
            if (bit)
            {
                count += (last - last_rank) - (first - first_rank);
            }
            const auto zeroes = row.zeroes();
            first = Map(first, first_rank, zeroes, bit);
            last = Map(last, last_rank, zeroes, bit);
        }
        return count;
    }

private:
    void Swap(DynamicWaveletMatrix &other) noexcept
    {
        rows_.swap(other.rows_);
        small_values_.swap(other.small_values_);
        std::swap(small_size_, other.small_size_);
        std::swap(uses_rows_, other.uses_rows_);
    }

    void BuildRows(std::span<const T> values)
    {
        std::vector<T> current(values.begin(), values.end());
        std::vector<T> next(values.size());
        for (int level = Bits - 1; level >= 0; --level)
        {
            auto &row = rows_[level];
            row.Build(current.size(), [&](Index index)
                      {
                          return (current[index] >> level) & T{1};
                      });
            if (level != 0)
            {
                Index zero = 0;
                Index one = row.zeroes();
                for (T value : current)
                {
                    auto &position = ((value >> level) & T{1}) ? one : zero;
                    next[position++] = value;
                }
                current.swap(next);
            }
        }
    }

    static Index Map(Index position, Index rank, Index zeroes, bool bit)
    {
        return bit ? zeroes + rank : position - rank;
    }

    static bool Fits(T value)
    {
        return (value >> (Bits - 1)) <= 1;
    }

    static void CheckValue([[maybe_unused]] T value)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (!Fits(value))
        {
            throw std::out_of_range("DynamicWaveletMatrix: value does not fit");
        }
#endif
    }

    void CheckPosition([[maybe_unused]] Index position) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (position >= size())
        {
            throw std::out_of_range("DynamicWaveletMatrix: position");
        }
#endif
    }

    void CheckRange([[maybe_unused]] Index first, [[maybe_unused]] Index last) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (first > last || last > size())
        {
            throw std::out_of_range("DynamicWaveletMatrix: range");
        }
#endif
    }

    void PrepareInsert()
    {
        for (auto &row : rows_)
        {
            row.PrepareInsert();
        }
    }

    void InsertValue(Index position, T value)
    {
        for (int level = Bits - 1; level >= 0; --level)
        {
            auto &row = rows_[level];
            const bool bit = (value >> level) & T{1};
            const Index zeroes = row.zeroes();
            position = Map(position, row.insert(position, bit), zeroes, bit);
        }
    }

    T EraseValue(Index position)
    {
        T value = 0;
        for (int level = Bits - 1; level >= 0; --level)
        {
            auto &row = rows_[level];
            const Index zeroes = row.zeroes();
            const auto [rank, bit] = row.erase(position);
            if (bit)
            {
                value |= T{1} << level;
            }
            position = Map(position, rank, zeroes, bit);
        }
        return value;
    }

    // 少数要素は直に保存する。行へ移した後は、削除で短くなっても行を使う。
    static constexpr Index kSmallSize = 8;
    std::array<T, kSmallSize> small_values_{};
    Index small_size_ = 0;
    bool uses_rows_ = false;
    std::array</*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::WaveletDynamicBits, Bits> rows_;
};

template <std::unsigned_integral T, class Allocator>
DynamicWaveletMatrix(const std::vector<T, Allocator> &, std::uint64_t = {})
    -> DynamicWaveletMatrix<T>;

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
