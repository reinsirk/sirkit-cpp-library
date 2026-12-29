#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: adea4a9d7fcfa84b59fc0d879e9cba93d81a8d301417953b4b20f4a7a0892308
// Verify: https://atcoder.jp/contests/abc241/tasks/abc241_d
// Submission: https://atcoder.jp/contests/abc241/submissions/81752543

// Library: DataStructure/Dynamic_Wavelet_Matrix.cpp
// SPDX-License-Identifier: CC0-1.0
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
// 長さnなら更新は償却O(Bits * log(n+2))、検索はO(Bits * log(n+2))。
// 領域O(Bits * (1 + 最大長/64))ワード。挿入で長さがsize_tを超えればlength_error。
// 対応CPUではAVX2とPOPCNTを使う。
// SIRKIT_DISABLE_SIMDを定義すると専用処理を除いてビルドできる。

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

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__) && SIZE_MAX == UINT64_MAX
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

        Payload(const Words &data, int width) noexcept
            : words(data)
        {
            for (int i = 0; i < width / 64; ++i)
            {
                prefix[i + 1] = static_cast<std::uint16_t>(prefix[i] + CountBits(words[i]));
            }
        }

        [[nodiscard, gnu::always_inline]] int Rank(int length) const noexcept
        {
            const auto word = static_cast<unsigned>(length) / 64;
            const int offset = length % 64;
            // 長さが4096のときはマスクが0なので、配列の末尾を越えずに先頭語を使う。
            return prefix[word] + CountBits(words[word % kWords] & ((std::uint64_t{1} << offset) - 1));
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

    [[gnu::always_inline]] static inline int CountBits(std::uint64_t bits)
    {
        // ビット数を数える専用命令がない環境でもインライン展開できる。
        bits -= (bits >> 1) & UINT64_C(0x5555555555555555);
        bits = (bits & UINT64_C(0x3333333333333333)) + ((bits >> 2) & UINT64_C(0x3333333333333333));
        bits = (bits + (bits >> 4)) & UINT64_C(0x0f0f0f0f0f0f0f0f);
        return static_cast<int>((bits * UINT64_C(0x0101010101010101)) >> 56);
    }

    static bool GetBit(const Words &words, int offset) noexcept
    {
        return (words[static_cast<unsigned>(offset) / 64] >> (offset % 64)) & 1U;
    }

    static void SetBit(Words &words, int offset, bool value) noexcept
    {
        auto &word = words[offset / 64];
        const auto mask = std::uint64_t{1} << (offset % 64);
        word = (word & ~mask) | (std::uint64_t{value} << (offset % 64));
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__) && SIZE_MAX == UINT64_MAX
    // 各語の最上位ビットを取り出し、4個の16ビット整数に詰める。
    [[gnu::target("avx2")]]
    static __m128i Carries(__m256i signs)
    {
        const auto counts = _mm256_srli_epi64(signs, 63);
        const auto pairs = _mm256_permutevar8x32_epi32(counts, _mm256_setr_epi32(0, 2, 4, 6, 0, 0, 0, 0));
        const auto packed = _mm256_castsi256_si128(pairs);
        return _mm_packs_epi32(packed, packed);
    }

    template <bool Inserting>
    [[gnu::target("avx2")]]
    static void ShiftWords(Words &words, std::uint16_t *prefix, bool value, int first, int last)
    {
        const auto change = _mm_set1_epi16(static_cast<std::int16_t>(value));
        // 右へずらす場合は先頭から、左へずらす場合は末尾から書き換える。
        for (int done = 0; done + 4 <= last - first; done += 4)
        {
            int i;
            if constexpr (Inserting)
            {
                i = last - 3 - done;
            }
            else
            {
                i = first + done;
            }
            auto *dest = reinterpret_cast<__m256i *>(words.data() + i);
            const auto here = _mm256_loadu_si256(dest);
            if constexpr (Inserting)
            {
                const auto next = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(words.data() + i - 1));
                auto *edge = prefix + i;
                const auto counts = _mm_loadu_si64(edge);
                const auto result = _mm256_or_si256(_mm256_slli_epi64(here, 1), _mm256_srli_epi64(next, 63));
                _mm256_storeu_si256(dest, result);
                _mm_storeu_si64(edge, _mm_sub_epi16(_mm_add_epi16(counts, change), Carries(next)));
            }
            else
            {
                const auto next = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(words.data() + i + 1));
                auto *edge = prefix + i + 1;
                const auto counts = _mm_loadu_si64(edge);
                const auto moved = _mm256_slli_epi64(next, 63);
                _mm256_storeu_si256(dest, _mm256_or_si256(_mm256_srli_epi64(here, 1), moved));
                _mm_storeu_si64(edge, _mm_add_epi16(_mm_sub_epi16(counts, change), Carries(moved)));
            }
        }
    }
#endif

    // 挿入点より後の各境界では、追加したビットを足し、境界を越えて出るビットを引く。
    // 葉を分割するときだけは最後に累積個数を作り直すため、prefixを渡さない。
    static void InsertBit(Words &words, int offset, int before_width, bool value, std::uint16_t *prefix = nullptr)
    {
        const int from = offset / 64;
        const int last = before_width / 64;
        int i = last;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__) && SIZE_MAX == UINT64_MAX
        if (prefix && last - from >= 4 && __builtin_cpu_supports("avx2"))
        {
            ShiftWords<true>(words, prefix, value, from, last);
            i = from + (last - from) % 4;
        }
#endif
        for (; i > from; --i)
        {
            const auto carry = words[i - 1] >> 63;
            words[i] = (words[i] << 1) | carry;
            if (prefix)
            {
                prefix[i] = static_cast<std::uint16_t>(prefix[i] + static_cast<int>(value) - static_cast<int>(carry));
            }
        }
        const auto lower = Mask(offset % 64);
        auto &word = words[from];
        word = (word & lower) | (std::uint64_t{value} << (offset % 64)) | ((word & ~lower) << 1);
    }

    // 削除では境界の直後から入るビットを足し、削除したビットを引く。
    // 先頭のワードもまとめてずらし、削除位置より下のビットを最後に戻す。
    static void EraseBit(Words &words, int offset, int before_width, std::uint16_t *prefix, bool value) noexcept
    {
        const int first = offset / 64;
        const int last = (before_width - 1) / 64;
        const auto mask = Mask(offset % 64);
        const auto low = words[first] & mask;
        int i = first;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__) && SIZE_MAX == UINT64_MAX
        if (last - first >= 4 && __builtin_cpu_supports("avx2"))
        {
            ShiftWords<false>(words, prefix, value, first, last);
            i = last - (last - first) % 4;
        }
#endif
        for (; i < last; ++i)
        {
            prefix[i + 1] = static_cast<std::uint16_t>(prefix[i + 1] + static_cast<int>(words[i + 1] & 1) - static_cast<int>(value));
            words[i] = (words[i] >> 1) | (words[i + 1] << 63);
        }
        words[last] >>= 1;
        words[first] = (words[first] & ~mask) | low;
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

    // ビットを置換するとき、各段で訪れた子を記録する。書き込んだ height_ 個だけを読み戻す。
    struct Step
    {
        Index node;
        int slot;
    };

    struct Leaf
    {
        Payload payload;
        int width, ones;
    };

    // 子の順序を保ち、子の境界ごとの全長と1の個数を保存する。
    struct Branch
    {
        int count = 0;
        std::array<Index, kFanout + 2> end{};
        std::array<Index, kFanout + 1> child{};
        std::array<Index, kFanout + 2> prefix{};

        int slot(Index position) const
        {
            if (count == 2)
            {
                return position >= end[1];
            }
            // 未使用の境界は最大値で埋めてある。最終境界は挿入位置のときだけ等しくなる。
            static_assert(kFanout == 12);
            const int a = (position >= end[1]) + (position >= end[2]) + (position >= end[3]) + (position >= end[4]);
            const int b = (position >= end[5]) + (position >= end[6]) + (position >= end[7]) + (position >= end[8]);
            const int c = (position >= end[9]) + (position >= end[10]) + (position >= end[11]);
            return std::min(a + b + c, count - 1);
        }
    };

    std::vector<Leaf> leaves_;
    std::vector<Branch> branches_;
    Index root_ = 0, free_leaf_ = 0, free_branch_ = 0;
    // 解放した葉の先頭語と、枝の先頭の子番号を空きリストに使う。
    Index open_leaves_ = 0, open_branches_ = 0;
    unsigned height_ = 0;
    // 検索の各段で根を読み直さず、全ビットが同じ段もここで判別する。
    Index zeroes_ = 0;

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

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__) && SIZE_MAX == UINT64_MAX
    // slotから右の子に続く境界を更新する。末尾の未使用部分は変えない。
    [[gnu::target("avx2")]]
    static void AddSuffixAvx2(Branch &node, int slot, Index length_delta, Index bit_delta)
    {
        const auto lo = _mm256_set1_epi64x(slot);
        const auto hi = _mm256_set1_epi64x(node.count + 1);
        const auto len = _mm256_set1_epi64x(static_cast<std::int64_t>(length_delta));
        const auto bit = _mm256_set1_epi64x(static_cast<std::int64_t>(bit_delta));
        for (int i = 1; i <= kFanout; i += 4)
        {
            const auto index = _mm256_set_epi64x(i + 3, i + 2, i + 1, i);
            const auto changed = _mm256_and_si256(_mm256_cmpgt_epi64(index, lo), _mm256_cmpgt_epi64(hi, index));
            auto *a = reinterpret_cast<__m256i *>(node.end.data() + i);
            auto *b = reinterpret_cast<__m256i *>(node.prefix.data() + i);
            _mm256_storeu_si256(a, _mm256_add_epi64(_mm256_loadu_si256(a), _mm256_and_si256(len, changed)));
            _mm256_storeu_si256(b, _mm256_add_epi64(_mm256_loadu_si256(b), _mm256_and_si256(bit, changed)));
        }
    }
#endif

    static void add_suffix(Branch &node, int slot, Index length_delta, Index bit_delta)
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__) && SIZE_MAX == UINT64_MAX
        // ビットの置換では累積長が変わらず、子が2個なら処理する境界は高々2個。
        // この場合は配列全体を読み書きせず、変わる境界だけを更新する。
        if (length_delta != 0 && node.count > 2 && __builtin_cpu_supports("avx2"))
        {
            AddSuffixAvx2(node, slot, length_delta, bit_delta);
            return;
        }
#endif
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
            InsertBit(leaf.payload.words, offset, leaf.width, value, leaf.payload.prefix.data());
            ++leaf.width;
            leaf.ones += value;
            if (leaf.width % 64 == 0)
            {
                leaf.payload.prefix[leaf.width / 64] = static_cast<std::uint16_t>(leaf.ones);
            }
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
            EraseBit(leaf.payload.words, offset, leaf.width, leaf.payload.prefix.data(), value);
            --leaf.width;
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

    [[gnu::always_inline]] inline Index rank_from(Index id, unsigned depth, Index position, Index value) const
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
    // ビット列の各要素は1ビットなので、添字型の最大値に達する場合がある。
    static Index NextSize(Index current)
    {
        if (current == std::numeric_limits<Index>::max())
        {
            throw std::length_error("DynamicWaveletMatrix: size");
        }
        return current + 1;
    }

    struct Location
    {
        Index rank;
        bool bit;
    };

private:
    [[gnu::always_inline]] inline Location LocateInternal(Index position) const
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
    [[gnu::always_inline]] inline std::pair<Index, Index> PairInternal(Index first, Index last) const
    {
        auto id = root_;
        auto depth = height_;
        Index rank = 0;
        for (; depth; --depth)
        {
            const Branch &branch = branches_[id - 1];
            const int slot = branch.slot(first);
            if (last > branch.end[slot + 1])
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

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__) && SIZE_MAX == UINT64_MAX
    // 木を下りる前に、葉で1の個数を数える命令を選ぶ。
    static bool UseFastQueries()
    {
        return __builtin_cpu_supports("popcnt");
    }

    [[gnu::target("popcnt")]]
    Location FastLocate(Index position) const
    {
        return LocateInternal(position);
    }

    [[gnu::target("popcnt")]]
    std::pair<Index, Index> FastPair(Index first, Index last) const
    {
        return PairInternal(first, last);
    }
#endif
public:
    // 64ビット以内なら木は葉1個で、最初のワードに列全体が収まる。
    Location LocateShort(Index position) const
    {
        const auto word = leaves_[root_ - 1].payload.words[0];
        return {static_cast<Index>(CountBits(word & Mask(static_cast<int>(position)))), static_cast<bool>((word >> position) & 1)};
    }

    // 最下段では次の位置を求めないので、累積個数を読まずにビットだけを返す。
    bool BitAt(Index position) const
    {
        auto id = root_;
        for (auto depth = height_; depth; --depth)
        {
            const auto &node = branches_[id - 1];
            const int slot = node.slot(position);
            position -= node.end[slot];
            id = node.child[slot];
        }
        return GetBit(leaves_[id - 1].payload.words, static_cast<int>(position));
    }

    [[gnu::always_inline]] Location Read(Index position, Index length) const
    {
        if (length <= 64)
        {
            return LocateShort(position);
        }
        if (!SingleLeaf())
        {
            return Locate(position);
        }
        const auto &bits = leaves_[root_ - 1].payload;
        const auto offset = static_cast<int>(position);
        return {static_cast<Index>(bits.Rank(offset)), GetBit(bits.words, offset)};
    }

    Location Locate(Index position) const
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__) && SIZE_MAX == UINT64_MAX
        if (UseFastQueries())
        {
            return FastLocate(position);
        }
#endif
        return LocateInternal(position);
    }

    std::pair<Index, Index> Ranks(Index first, Index last, Index length) const
    {
        if (last - first == length)
        {
            return {0, length - zeroes_};
        }
        if (length > 64)
        {
            return RankPair(first, last);
        }
        const auto word = leaves_[root_ - 1].payload.words[0];
        return {CountBits(word & Mask(static_cast<int>(first))), CountBits(word & Mask(static_cast<int>(last)))};
    }

    std::pair<Index, Index> RankPair(Index first, Index last) const
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__) && SIZE_MAX == UINT64_MAX
        if (UseFastQueries())
        {
            return FastPair(first, last);
        }
#endif
        return PairInternal(first, last);
    }

    Index size() const
    {
        return root_ == 0 ? 0 : totals(root_, height_).first;
    }

    Index zeroes() const
    {
        return zeroes_;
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
            for (int i = 0; i < width; i += 64)
            {
                std::uint64_t word = 0;
                for (int j = 0; j < std::min(width - i, 64); ++j)
                {
                    word |= std::uint64_t{bit_at(first + i + j) != 0} << j;
                }
                bits[i / 64] = word;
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
        zeroes_ = length - totals(root_, height_).second;
    }

    bool SingleLeaf() const
    {
        return height_ == 0;
    }

    void PrepareInsert()
    {
        if (root_ != 0 && height_ == 0 && leaves_[root_ - 1].width < kWidth)
        {
            return;
        }
        reserve_room(leaves_, 1 - std::min<Index>(1, open_leaves_));
        if (root_ != 0)
        {
            const Index slots = height_ + 1;
            reserve_room(branches_, slots - std::min(slots, open_branches_));
        }
    }

    Index insert(Index position, bool value)
    {
        zeroes_ += !value;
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
        zeroes_ -= !value;
        if (height_ && branches_[root_ - 1].count == 1)
        {
            const auto old_root = root_;
            root_ = branches_[old_root - 1].child[0];
            release_branch(old_root);
            --height_;
        }
        return {rank, value};
    }

    // 変更したワードより後の累積個数だけを補正する。未使用分は新たな境界が
    // できた時点で、葉全体の1の個数から書き直す。
    std::pair<Index, bool> replace_bit(Index position, bool value)
    {
        Index id = root_, rank = 0;
        std::array<Step, std::numeric_limits<Index>::digits> path;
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
            if (offset / 64 < leaf.width / 64)
            {
                const auto word = static_cast<std::int16_t>(offset / 64);
                const auto delta = static_cast<std::int16_t>(diff);
                for (std::int16_t i = 1; i <= kWords; ++i)
                {
                    leaf.payload.prefix[i] = static_cast<std::uint16_t>(leaf.payload.prefix[i] + (i > word ? delta : 0));
                }
            }
            leaf.ones += diff;
            zeroes_ -= static_cast<Index>(diff);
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
    using Row = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::WaveletDynamicBits;

public:
    explicit DynamicWaveletMatrix(
        std::span<const T> values = {},
        std::uint64_t = 0)
    {
        for (T value : values)
        {
            CheckValue(value);
        }
        size_ = values.size();
        if (size_ <= kSmallSize)
        {
            std::copy(values.begin(), values.end(), small_values_.begin());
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
        return size_;
    }

    [[nodiscard]] bool empty() const
    {
        return size() == 0;
    }

    [[nodiscard]] T access(Index position) const
    {
        // 保存形式を先に分け、短い列を繰り返し読むときに形式の判定をループの外に出せるようにする。
        if (!uses_rows_)
        {
            CheckPosition(position);
            return small_values_[position];
        }
        CheckPosition(position);
        return Suffix(position, Bits - 1);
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
            if (size_ < kSmallSize)
            {
                std::move_backward(small_values_.begin() + position, small_values_.begin() + size_,
                                   small_values_.begin() + size_ + 1);
                small_values_[position] = value;
                ++size_;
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
        const Index length = Row::NextSize(size_);
        PrepareInsert();
        InsertValue(position, value);
        size_ = length;
    }

    T erase(Index position)
    {
        CheckPosition(position);
        if (!uses_rows_)
        {
            const auto old = small_values_[position];
            std::move(small_values_.begin() + position + 1, small_values_.begin() + size_,
                      small_values_.begin() + position);
            --size_;
            return old;
        }
        --size_;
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
        SetRows(position, value);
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
            if (last - first == 1)
            {
                return small_values_[first];
            }
            std::array<T, kSmallSize> work;
            unsigned n = 0;
            for (auto i = first; i < last; ++i)
            {
                unsigned j = n++;
                const T x = small_values_[i];
                while (j > 0 && x < work[j - 1])
                {
                    work[j] = work[j - 1];
                    --j;
                }
                work[j] = x;
            }
            return work[k];
        }
        T value = 0;
        const auto length = size();
        for (int level = Bits - 1; level >= 0; --level)
        {
            if (last - first == 1)
            {
                return value | Suffix(first, level);
            }
            const auto &row = rows_[level];
            if (row.zeroes() == length)
            {
                continue;
            }
            if (row.zeroes() == 0)
            {
                value |= T{1} << level;
                continue;
            }
            const auto [first_rank, last_rank] = row.Ranks(first, last, length);
            const Index zero_count = (last - last_rank) - (first - first_rank);
            const bool bit = k >= zero_count;
            k -= zero_count & (Index{0} - static_cast<Index>(bit));
            value |= static_cast<T>(bit) << level;
            first = Map(first, first_rank, row.zeroes(), bit);
            last = Map(last, last_rank, row.zeroes(), bit);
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
            return CountSmall(first, last, [&](T x)
                              {
                                  return x == value;
                              });
        }
        return CountRows<false>(first, last, value);
    }

    [[nodiscard, gnu::always_inline]] Index count_less(Index first, Index last, T bound) const
    {
        CheckRange(first, last);
        if (!Fits(bound))
        {
            return last - first;
        }
        if (!uses_rows_)
        {
            return CountSmall(first, last, [&](T x)
                              {
                                  return x < bound;
                              });
        }
        return CountRows<true>(first, last, bound);
    }

private:
    template <bool Less>
    Index CountRows(Index first, Index last, T bound) const
    {
        Index count = 0;
        const auto length = size();
        for (int level = Bits - 1; level >= 0 && first != last; --level)
        {
            const auto &row = rows_[level];
            const bool bit = (bound >> level) & T{1};
            const auto zeroes = row.zeroes();
            if (zeroes == length || zeroes == 0)
            {
                if (bit == (zeroes == 0))
                {
                    continue;
                }
                return Less ? count + (bit ? last - first : 0) : 0;
            }
            const auto [first_rank, last_rank] = row.Ranks(first, last, length);
            if constexpr (Less)
            {
                count += ((last - last_rank) - (first - first_rank)) & (Index{0} - static_cast<Index>(bit));
            }
            first = Map(first, first_rank, row.zeroes(), bit);
            last = Map(last, last_rank, row.zeroes(), bit);
        }
        return Less ? count : last - first;
    }

    // 各段が1ワードに収まるときは、同じ手順ですべての段を読む。
    T SuffixShort(Index position, int level) const
    {
        T value = 0;
        for (; level > 0; --level)
        {
            const auto &row = rows_[level];
            const auto [rank, bit] = row.LocateShort(position);
            value |= static_cast<T>(bit) << level;
            position = Map(position, rank, row.zeroes(), bit);
        }
        return value | static_cast<T>(rows_.front().BitAt(position));
    }
    T Suffix(Index position, int level) const
    {
        T value = 0;
        const auto length = size();
        if (length <= 64)
        {
            return SuffixShort(position, level);
        }
        for (; level > 0; --level)
        {
            const auto &row = rows_[level];
            const auto zeroes = row.zeroes();
            if (zeroes == length)
            {
                continue;
            }
            if (zeroes == 0)
            {
                value |= T{1} << level;
                continue;
            }
            const auto info = row.Read(position, length);
            value |= static_cast<T>(info.bit) << level;
            position = info.bit ? info.rank + zeroes : position - info.rank;
        }
        return value | static_cast<T>(rows_.front().BitAt(position));
    }

    void Swap(DynamicWaveletMatrix &other) noexcept
    {
        rows_.swap(other.rows_);
        small_values_.swap(other.small_values_);
        std::swap(size_, other.size_);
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
            if (level != 0 && row.zeroes() != 0 && row.zeroes() != current.size())
            {
                Index zero = 0;
                Index one = row.zeroes();
                for (T value : current)
                {
                    const Index bit = (value >> level) & T{1};
                    next[bit ? one : zero] = value;
                    one += bit;
                    zero += 1 - bit;
                }
                current.swap(next);
            }
        }
    }

    static Index Map(Index position, Index rank, Index zeroes, bool bit)
    {
        const Index mask = Index{0} - static_cast<Index>(bit);
        return ((zeroes + rank) & mask) | ((position - rank) & ~mask);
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

    // 短い列の保存用配列は末尾まで初期化してあり、範囲外の結果は捨てる。
    [[gnu::always_inline]] Index CountSmall(Index first, Index last, auto matches) const
    {
        if (size_ <= 1)
        {
            return static_cast<unsigned>(first != last) & static_cast<unsigned>(matches(small_values_[0]));
        }
        if (size_ == 2)
        {
            // 各ビットが対応する添字を表し、[first, last) の部分だけが1になる。
            const unsigned mask = (1U << last) - (1U << first);
            return (mask & static_cast<unsigned>(matches(small_values_[0]))) + ((mask >> 1) & static_cast<unsigned>(matches(small_values_[1])));
        }
        unsigned result = 0;
        for (unsigned i = 0; i < kSmallSize; ++i)
        {
            // 差を符号なしで取ると、first未満の添字も範囲から外れる。
            const auto inside = i - static_cast<unsigned>(first) < static_cast<unsigned>(last - first);
            result += static_cast<unsigned>(inside) & static_cast<unsigned>(matches(small_values_[i]));
        }
        return result;
    }

    void PrepareInsert()
    {
        for (auto &row : rows_)
        {
            row.PrepareInsert();
        }
    }

    void SetRows(Index position, T value)
    {
        // 最初にビットが変わる段までは元の位置をたどるだけでよい。
        const auto length = size();
        int level = Bits - 1;
        for (; level > 0; --level)
        {
            const auto &row = rows_[level];
            const auto zeroes = row.zeroes();
            const bool bit = (value >> level) & T{1};
            if (zeroes == length || zeroes == 0)
            {
                if (bit != (zeroes == 0))
                {
                    break;
                }
            }
            else
            {
                const auto [rank, old] = row.Read(position, length);
                if (old != bit)
                {
                    break;
                }
                position = Map(position, rank, zeroes, bit);
            }
        }
        // 最初の変更は置換で済む。下の段でも、葉が1個なら削除直後の挿入で
        // 元の幅に戻り、全ビットが同じなら置換だけで済む。
        for (int lower = 0; lower < level; ++lower)
        {
            auto &row = rows_[lower];
            if (!row.SingleLeaf() && row.zeroes() != 0 && row.zeroes() != length)
            {
                row.PrepareInsert();
            }
        }
        Index destination = position;
        for (; level >= 0; --level)
        {
            auto &row = rows_[level];
            const bool bit = (value >> level) & T{1};
            const Index zeroes = row.zeroes();
            // 全ビットが同じなら分割は恒等写像。新しいビットだけが違うときは、
            // 移動先の1か所を書き換え、次の段では新しい組の唯一の位置に進む。
            if (zeroes == length || zeroes == 0)
            {
                if (bit != (zeroes == 0))
                {
                    row.replace_bit(destination, bit);
                    destination = bit ? length - 1 : 0;
                }
                continue;
            }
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
    Index size_ = 0;
    bool uses_rows_ = false;
    std::array<Row, Bits> rows_;
};

template <std::unsigned_integral T, class Allocator>
DynamicWaveletMatrix(const std::vector<T, Allocator> &, std::uint64_t = {})
    -> DynamicWaveletMatrix<T>;

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


// Library: Algorithm/Coordinate_Compression.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/coordinate_compression.md
//
// API一覧
// CoordinateCompression(values,compare={}): 登録値をcompare順に並べ、等価な値をまとめる。O(n log(n+1))時間、O(n)領域。
// 既定はstd::less<>。valuesにはvector<T>またはspan<const T>を渡す。既定構築は空。
// lower_bound(x)/upper_bound(x): 比較順でxと同じ位置以降/xより後の最初の添字。なければsize()。各O(log(u+1))。
// find(x): 等価な登録値の添字を返す。なければnullopt。O(log(u+1))。
// value(i): 登録値への参照を返す。検査有効時は範囲外でout_of_range。O(1)。
// values(): 登録値のconst span。size()/empty(): 異なる値の数/空か。各O(1)。
// uは等価類の数。コピー・ムーブ構築はO(1)、登録値を共有する。参照は所有するオブジェクトの寿命内で使う。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_COORDINATE_COMPRESSION_DEFINED
#define SIRKIT_COORDINATE_COMPRESSION_DEFINED

template <class T, class Compare = std::less<>>
    requires(!std::same_as<T, bool>)
class CoordinateCompression
{
    struct State
    {
        std::vector<T> values;
        [[no_unique_address]] Compare compare;

        State(std::vector<T> source, Compare order) : values(std::move(source)), compare(std::move(order))
        {
            const auto before = std::cref(compare);
            std::ranges::sort(values, before);
            auto kept = values.begin();
            for (auto current = values.begin(); current != values.end(); ++current)
            {
                // 整列済みなので、直前の代表値より後ろの値だけを残す。
                if (kept != values.begin() && !before(*(kept - 1), *current))
                {
                    continue;
                }
                if (kept != current)
                {
                    *kept = std::move(*current);
                }
                ++kept;
            }
            values.erase(kept, values.end());
        }
    };

public:
    CoordinateCompression() = default;

    explicit CoordinateCompression(std::vector<T> values, Compare compare = {})
        : state_(std::make_shared<const State>(std::move(values), std::move(compare)))
    {
    }

    explicit CoordinateCompression(std::span<const T> values, Compare compare = {})
        : CoordinateCompression(std::vector<T>(values.begin(), values.end()), std::move(compare))
    {
    }

    [[nodiscard]] std::span<const T> values() const noexcept
    {
        return state_ ? std::span<const T>(state_->values) : std::span<const T>{};
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return values().size();
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return values().empty();
    }

    template <class Key>
    [[nodiscard]] std::size_t lower_bound(const Key &value) const
    {
        if (!state_)
        {
            return 0;
        }
        const auto first = state_->values.begin(), last = state_->values.end();
        return static_cast<std::size_t>(std::lower_bound(first, last, value, std::cref(state_->compare)) - first);
    }

    template <class Key>
    [[nodiscard]] std::size_t upper_bound(const Key &value) const
    {
        if (!state_)
        {
            return 0;
        }
        const auto first = state_->values.begin(), last = state_->values.end();
        return static_cast<std::size_t>(std::upper_bound(first, last, value, std::cref(state_->compare)) - first);
    }

    template <class Key>
    [[nodiscard]] std::optional<std::size_t> find(const Key &value) const
    {
        const auto id = lower_bound(value);
        if (id == size() || state_->compare(value, state_->values[id]))
        {
            return std::nullopt;
        }
        return id;
    }

    [[nodiscard]] const T &value(std::size_t id) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (id >= size())
        {
            throw std::out_of_range("CoordinateCompression: rank out of range");
        }
#endif
        return values()[id];
    }

private:
    std::shared_ptr<const State> state_;
};

template <class T, std::size_t Extent, class Compare = std::less<>>
CoordinateCompression(std::span<T, Extent>, Compare = {}) -> CoordinateCompression<std::remove_const_t<T>, Compare>;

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


#include <bit>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

struct Query
{
    int type;
    std::uint64_t value;
    std::size_t k = 0;
};

int main()
{
    std::size_t query_count;
    verify_in >> query_count;
    std::vector<Query> queries(query_count);
    std::vector<std::uint64_t> keys;
    keys.reserve(query_count);
    for (auto &query : queries)
    {
        verify_in >> query.type >> query.value;
        if (query.type != 1)
        {
            verify_in >> query.k;
        }
        keys.push_back(query.value);
    }

    const sirkit::CoordinateCompression coordinates(std::move(keys));
    constexpr int bits = std::bit_width(200'000u);
    sirkit::DynamicWaveletMatrix<std::uint32_t, bits> values;
    for (const auto &[type, value, k] : queries)
    {
        const auto index = static_cast<std::uint32_t>(coordinates.lower_bound(value));
        if (type == 1)
        {
            values.insert(values.size(), index);
        }
        else
        {
            const std::size_t n = values.size();
            const std::size_t rank = values.count_less(0, n, index + (type == 2));
            if ((type == 2 ? rank : n - rank) < k)
            {
                verify_out << -1 << '\n';
            }
            else
            {
                const auto found = values.kth_smallest(0, n, type == 2 ? rank - k : rank + k - 1);
                verify_out << coordinates.value(found) << '\n';
            }
        }
    }
}
