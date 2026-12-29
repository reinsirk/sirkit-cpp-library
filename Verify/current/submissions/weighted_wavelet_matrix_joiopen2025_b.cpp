#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 3a995493378070c71d2755f1aed64e158c425f0ee2609cd029032aea9def3a21
// Verify: https://atcoder.jp/contests/joiopen2025/tasks/joiopen2025_b
// Submission: https://atcoder.jp/contests/joiopen2025/submissions/81753388

// Library: DataStructure/Weighted_Wavelet_Matrix.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（重み和での境界探索）: https://info.atcoder.jp/entry/algorithm_lectures/wavelet_matrix_advanced
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/weighted_wavelet_matrix.md
//
// API一覧
// WeightedWaveletMatrix<Key,Sum>(keys,weights): 同じ長さのキー列と重み列。サイズはINT_MAX以下。
// sum(l,r): 元の位置区間[l,r)の重み和。O(1)。
// count_sum_less/less_equal(l,r,x): キーがx未満／以下の個数と重み和。O(1+B)。
// count_sum_equal(l,r,x): キーがxと等しい要素の個数と重み和。O(1+B)。
// kth_smallest(l,r,k): キーの昇順で0始まりのk番目。0<=k<r-l。O(1+B)。
// count_sum(l,r,lo,hi): lo<=key<hiの個数と重み和。lo>=hiはゼロ。O(1+B)。
// partition_prefix_by_key(l,r,pred): pred(key,{個数,重み和})をkey以下の集計に適用する。
// KeyPrefix{first_rejected,accepted}: 全体のキー順で最初の偽のキーと、それより小さいキーの集計。
//   すべて真ならnulloptと区間全体の集計。同じキーは一括で扱う。判定は真の後に偽が続くこと。O(1+B)。
// size()/empty(): 要素数／空か。O(1)。Bは異なるキーの個数σに対しceil(log2(σ))、空では0。
// 構築は64ビット以下の整数キーでO(1+n(1+B))、一般のキーでO(1+n log(n+1))時間。
// 格納O(1+n(1+B))領域。キーは全順序、Sum{}は加法の単位元。
// 整数の和は型の幅で剰余演算。その他のSumは可換な加法と減法を備える。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_WEIGHTED_WAVELET_MATRIX_DEFINED
#define SIRKIT_WEIGHTED_WAVELET_MATRIX_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
template <class S, bool Integral = std::is_integral_v<S> && !std::is_same_v<S, bool>>
struct WeightedWaveletStorage
{
    using Type = S;
};

template <class S>
struct WeightedWaveletStorage<S, true>
{
    using Type = std::make_unsigned_t<S>;
};

inline std::size_t CheckedWeightedWaveletSize(std::size_t count)
{
    if (count > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("WeightedWaveletMatrix: too many values");
    }
    return count;
}
}

template <std::totally_ordered Key = std::int64_t, class Sum = std::int64_t>
    requires std::copyable<Key> && std::copyable<Sum> && std::default_initializable<Sum>
class WeightedWaveletMatrix
{
    static_assert(!std::is_same_v<Sum, bool>);

public:
    using CountSum = std::pair<std::size_t, Sum>;

    struct KeyPrefix
    {
        std::optional<Key> first_rejected;
        CountSum accepted;
    };

    WeightedWaveletMatrix() = default;

    WeightedWaveletMatrix(std::span<const Key> keys, std::span<const Sum> weights)
    {
        if (keys.size() != weights.size())
        {
            throw std::invalid_argument("WeightedWaveletMatrix: mismatched sizes");
        }
        const auto n = /*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckedWeightedWaveletSize(keys.size());
        if (n == 0)
        {
            return;
        }

        size_ = n;
        auto ranks = BuildRanks(keys);
        BuildRankBuckets();
        if constexpr (std::integral<Stored>)
        {
            // キーと重みがともに一定なら、個数と1個分の重みだけで集計できる。
            if (alphabet_.size() == 1 &&
                std::all_of(weights.begin(), weights.end(), [first = weights.front()](Sum value) { return value == first; }))
            {
                total_prefix_.push_back(Pack(weights.front()));
                return;
            }
        }
        total_prefix_.reserve(n + 1);
        total_prefix_.emplace_back();
        for (const auto &weight : weights)
        {
            total_prefix_.push_back(Add(total_prefix_.back(), Pack(weight)));
        }
        if (ranks.empty())
        {
            return;
        }

        if constexpr (kCanNarrow)
        {
            // 重みがキーと一致するなら、順位から元の重みも復元できる。
            if (std::equal(keys.begin(), keys.end(), weights.begin(), [](Key key, Sum weight)
            {
                return static_cast<Stored>(key) == Pack(weight);
            }))
            {
                BuildLevels<true>(std::move(ranks), weights);
                return;
            }
        }
        BuildLevels<false>(std::move(ranks), weights);
    }

    WeightedWaveletMatrix(const WeightedWaveletMatrix &) = default;

    WeightedWaveletMatrix &operator=(const WeightedWaveletMatrix &other)
    {
        if (this != &other)
        {
            WeightedWaveletMatrix next(other);
            Swap(next);
        }
        return *this;
    }

    WeightedWaveletMatrix(WeightedWaveletMatrix &&other) noexcept
    {
        Swap(other);
    }

    WeightedWaveletMatrix &operator=(WeightedWaveletMatrix &&other) noexcept
    {
        if (this != &other)
        {
            WeightedWaveletMatrix next(std::move(other));
            Swap(next);
        }
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return size_;
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return size() == 0;
    }

    [[nodiscard]] Sum sum(std::size_t left, std::size_t right) const
    {
        CheckRange(left, right);
        if constexpr (std::integral<Stored>)
        {
            return empty() ? Sum{} : Unpack(Total(left, right));
        }
        else
        {
            return left == right ? Sum{} : Unpack(Total(left, right));
        }
    }

    [[nodiscard]] CountSum count_sum_less(std::size_t left, std::size_t right, const Key &upper) const
    {
        return CountBelow<false>(left, right, upper);
    }

    [[nodiscard]] CountSum count_sum_less_equal(std::size_t left, std::size_t right, const Key &upper) const
    {
        return CountBelow<true>(left, right, upper);
    }

    [[nodiscard]] CountSum count_sum(std::size_t left, std::size_t right, const Key &lower, const Key &upper) const
    {
        CheckRange(left, right);
        if (left == right || !(lower < upper))
        {
            return {};
        }
        if constexpr (kCanNarrow)
        {
            if (CanScan(left, right))
            {
                return Export(ScanValues(left, right, [&](Key key) { return lower <= key && key < upper; }));
            }
        }
        return RankBand(left, right, LowerRank(lower), LowerRank(upper));
    }

    [[nodiscard]] CountSum count_sum_equal(std::size_t left, std::size_t right, const Key &key) const
    {
        CheckRange(left, right);
        if (left == right)
        {
            return {};
        }
        if constexpr (kCanNarrow)
        {
            if (CanScan(left, right))
            {
                return Export(ScanValues(left, right, [&](Key value) { return value == key; }));
            }
        }
        std::size_t rank;
        if constexpr (kCanIndexKeys)
        {
            if (key < alphabet_.front() || alphabet_.back() < key)
            {
                return {};
            }
            rank = key == alphabet_.front() ? 0 : InteriorRank<false>(key);
        }
        else
        {
            rank = InteriorRank<false>(key);
        }
        if (rank == alphabet_.size() || alphabet_[rank] != key)
        {
            return {};
        }
        return RankBand(left, right, rank, rank + 1);
    }

    [[nodiscard]] Key kth_smallest(std::size_t left, std::size_t right, std::size_t k) const
    {
        CheckRange(left, right);
#ifndef SKIP_RUNTIME_CHECKS
        if (k >= right - left)
        {
            ThrowOutOfRange("WeightedWaveletMatrix: invalid rank");
        }
#endif
        if (levels_.empty())
        {
            const auto index = reversed_ ? size() - right + k : left + k;
            if (run_ends_.empty())
            {
                // 全て等しいときと、全て異なるときは順位表を省略する。
                return alphabet_[alphabet_.size() == 1 ? 0 : index];
            }
            // この位置の手前までの境界で、隣と異なる値に切り替わった回数を求める。
            const auto &block = ordered_blocks_[index / 32];
            const auto bits = block.changes & ((Index{1} << (index % 32)) - 1);
            return alphabet_[block.before + std::popcount(bits)];
        }
        std::size_t rank = 0;
        for (const auto &level : levels_)
        {
            rank <<= 1;
            const auto left_zero = level.rank_zero(left);
            const auto right_zero = level.rank_zero(right);
            if (k < right_zero - left_zero)
            {
                left = left_zero;
                right = right_zero;
            }
            else
            {
                k -= right_zero - left_zero;
                ++rank;
                left = level.zeros + (left - left_zero);
                right = level.zeros + (right - right_zero);
            }
        }
        return alphabet_[rank];
    }

    template <class Predicate>
        requires std::predicate<Predicate &, const Key &, const CountSum &>
    [[nodiscard]] KeyPrefix partition_prefix_by_key(std::size_t left, std::size_t right, Predicate pred) const
    {
        CheckRange(left, right);
        if (height_ == 0)
        {
            return OrderedPartition(left, right, pred);
        }
        const CountSum all{right - left, Unpack(Subtract(total_prefix_[right], total_prefix_[left]))};
        if (std::invoke(pred, alphabet_.back(), all))
        {
            return {std::nullopt, all};
        }
        if (height_ == 1)
        {
            const auto &level = levels_.front();
            const auto a = level.rank_zero(left);
            const auto b = level.rank_zero(right);
            const auto zeros = Export({b - a, BottomSum(level, a, b, 1)});
            if (std::invoke(pred, alphabet_.front(), zeros))
            {
                return {alphabet_.back(), zeros};
            }
            return {alphabet_.front(), {}};
        }

        if constexpr (kCanNarrow)
        {
            // 境界探索では判定のたびに走査するため、段数が多い場合だけ切り替える。
            if (height_ > kScanBoundaryHeight && CanScan(left, right))
            {
                return StepBoundary(pred, [&](std::size_t mid)
                {
                    const auto key = alphabet_[mid];
                    return ScanValues(left, right, [key](Key x) { return x <= key; });
                });
            }
        }
        Partial accepted{};
        std::size_t first_rank = 0;
        std::size_t shift = height_;
        // いまの順位範囲の末尾では判定が偽。範囲より小さいキーの集計を accepted に保つ。
        // 前方和の型が同じ段をまとめてたどる。
        const auto descend = [&](std::span<const Level> levels, auto field)
        {
            for (const auto &level : levels)
            {
                const auto split_rank = first_rank + (std::size_t{1} << --shift);
                const auto left_zero = level.rank_zero(left);
                const auto right_zero = level.rank_zero(right);
                if (split_rank < alphabet_.size())
                {
                    const Partial through_zero{
                        accepted.first + (right_zero - left_zero),
                        Add(accepted.second, PrefixDifference(level.*field, left_zero, right_zero, split_rank))};
                    const CountSum candidate = Export(through_zero);
                    if (std::invoke(pred, alphabet_[split_rank - 1], candidate))
                    {
                        accepted = through_zero;
                        first_rank = split_rank;
                        left = level.zeros + (left - left_zero);
                        right = level.zeros + (right - right_zero);
                        continue;
                    }
                }
                left = left_zero;
                right = right_zero;
            }
        };
        const std::span levels(levels_.data(), height_);
        descend(levels.first(height_ - narrow_height_), &Level::zero_prefix);
        if constexpr (kCanNarrow)
        {
            if (narrow_height_ != 0)
            {
                descend(levels.last(narrow_height_).first(narrow_height_ - suffix_), &Level::narrow_prefix);
                if (suffix_ > 1)
                {
                    return PackedBoundary<kPackedHeight>(PackedPrefix(right) - PackedPrefix(left), first_rank, accepted, pred);
                }
                return FinalBoundary(left, right, first_rank, accepted, pred);
            }
        }
        return {alphabet_[first_rank], Export(accepted)};
    }

private:
    using Stored = typename /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::WeightedWaveletStorage<Sum>::Type;
    using Index = std::uint32_t;
    using Partial = std::pair<std::size_t, Stored>;

    struct Level
    {
        // nが64の倍数でもrank_zero(n)を読めるように、末尾に0語を置く。
        explicit Level(std::size_t n) : words((n + 63) / 64 + 1), zeros_before(words.size())
        {
        }

        [[nodiscard]] std::size_t rank_zero(std::size_t index) const noexcept
        {
            const auto word = index / 64;
            const auto mask = (std::uint64_t{1} << (index % 64)) - 1;
            return zeros_before[word] + std::popcount(words[word] & mask);
        }

        std::vector<std::uint64_t> words;
        std::vector<Index> zeros_before;
        // 0側の前方和が必要な段では、どちらか一方を使う。
        std::vector<Stored> zero_prefix;
        std::vector<Index> narrow_prefix;
        std::size_t zeros = 0;
    };

    std::vector<Key> alphabet_;
    // キーと整数重みがともに一定なら、前方和の代わりに重み1個を置く。
    std::vector<Stored> total_prefix_;
    std::vector<Level> levels_;
    std::vector<Index> rank_cuts_;
    std::vector<Index> run_ends_;
    struct OrderedBlock
    {
        Index before = 0;
        Index changes = 0;
    };
    std::vector<OrderedBlock> ordered_blocks_;
    std::size_t size_ = 0;
    std::uint64_t rank_step_ = 0;
    unsigned rank_shift_ = 0;
    bool reversed_ = false;
    std::uint8_t suffix_ = 1;
    // 行列の高さは高々 31。照会時は Level の配列長から毎回求め直さない。
    std::uint8_t height_ = 0;
    // キーと個数から和を復元できる最下段と、その上の32ビット前方和を使う段の合計。
    std::size_t narrow_height_ = 0;

    // 下位4ビットが表す16種類の出現数を、各2ビットでまとめる。
    using PackedCounts = std::uint32_t;
    static constexpr int kPackedMinHeight = 10;
    static constexpr unsigned kPackedHeight = 4;
    static constexpr unsigned kDigitBits = 2;
    static constexpr std::size_t kPackedWidth = std::size_t{1} << kPackedHeight;
    static constexpr PackedCounts kMaxMultiplicity = (PackedCounts{1} << kDigitBits) - 1;
    static_assert(kPackedWidth * kDigitBits == std::numeric_limits<PackedCounts>::digits);

    // 前方和は4要素おきに保存し、端数は最大3回のシフトと加算で補う。
    struct CountBlock
    {
        PackedCounts base = 0;
        std::array<std::uint8_t, 4> shift{};
    };
    std::vector<CountBlock> tail_counts_;

    PackedCounts PackedPrefix(std::size_t index) const noexcept
    {
        const auto &block = tail_counts_[index / 4];
        const auto take = index % 4;
        PackedCounts counts = block.base;
        counts += static_cast<PackedCounts>(take > 0) << block.shift[0];
        counts += static_cast<PackedCounts>(take > 1) << block.shift[1];
        counts += static_cast<PackedCounts>(take > 2) << block.shift[2];
        return counts;
    }

    static constexpr bool kCanIndexKeys =
        std::integral<Key> && !std::same_as<Key, bool> && sizeof(Key) <= sizeof(std::uint64_t);

    static constexpr std::size_t kScanLimit = 16;
    static constexpr std::size_t kScanBoundaryHeight = 18;
    static constexpr bool kCanNarrow = kCanIndexKeys && std::integral<Stored> && sizeof(Stored) == sizeof(std::uint64_t);

    [[nodiscard]] std::uint64_t KeyOffset(Key key) const noexcept
        requires kCanIndexKeys
    {
        return KeyDistance(alphabet_.front(), key);
    }

    [[nodiscard]] static std::uint64_t KeyDistance(Key minimum, Key key) noexcept
        requires kCanIndexKeys
    {
        using U = std::make_unsigned_t<Key>;
        return static_cast<U>(static_cast<U>(key) - static_cast<U>(minimum));
    }

    void BuildRankBuckets()
    {
        if constexpr (kCanIndexKeys)
        {
            if (!rank_cuts_.empty() || alphabet_.size() < 512)
            {
                return;
            }
            // 最小キーからの差を使い、上位ビットごとに順位の範囲を区切る。
            const auto bits = std::min(14, std::bit_width(alphabet_.size()) - 1);
            const auto span = KeyOffset(alphabet_.back());
            // キーの種類が等間隔なら、最小キーからの差を間隔で割るだけで順位を得る。
            const auto step = KeyOffset(alphabet_[1]);
            const auto gaps = alphabet_.size() - 1;
            if (span / gaps == step && span % gaps == 0)
            {
                std::uint64_t mismatch = 0;
                for (std::size_t i = 2; i < gaps; ++i)
                {
                    mismatch |= KeyOffset(alphabet_[i]) ^ (step * i);
                }
                if (mismatch == 0)
                {
                    rank_step_ = step;
                    return;
                }
            }
            const auto width = std::bit_width(span);
            // 相異なるキーがσ個なら、最大と最小の差は少なくともσ-1。
            rank_shift_ = static_cast<unsigned>(width - bits);
            const auto last = static_cast<std::size_t>(span >> rank_shift_);
            rank_cuts_.resize(last + 2);
            Index rank = 0;
            for (std::size_t bucket = 0; bucket <= last; ++bucket)
            {
                const auto left = static_cast<std::uint64_t>(bucket) << rank_shift_;
                // 最終バケットの左端も最大キー以下なので、末尾のキーまでに止まる。
                while (KeyOffset(alphabet_[rank]) < left)
                {
                    ++rank;
                }
                rank_cuts_[bucket] = rank;
            }
            rank_cuts_.back() = static_cast<Index>(alphabet_.size());
        }
    }

    template <bool Reversed>
    void BuildOrdered(std::span<const Key> keys)
    {
        // 昇順で見た同じキーの区間の右端を記録する。降順なら元の添字を反転すればよい。
        reversed_ = Reversed;
        // ビット i は昇順で位置 i から i+1 へ移るときにキーが変わるかを表す。
        std::size_t distinct = 1;
        ordered_blocks_.resize((keys.size() + 31) / 32);
        const auto boundary = [&](std::size_t offset)
        {
            const auto i = Reversed ? keys.size() - 2 - offset : offset;
            return Index{keys[i] != keys[i + 1]};
        };
        std::size_t start = 0;
        for (; start + 32 < keys.size(); start += 32)
        {
            Index changes = 0;
            for (unsigned bit = 0; bit < 32; ++bit)
            {
                changes |= boundary(start + bit) << bit;
            }
            ordered_blocks_[start / 32] = {static_cast<Index>(distinct - 1), changes};
            distinct += std::popcount(changes);
        }
        auto &last = ordered_blocks_.back();
        last.before = static_cast<Index>(distinct - 1);
        for (std::size_t pos = start; pos + 1 < keys.size(); ++pos)
        {
            last.changes |= boundary(pos) << (pos - start);
        }
        distinct += std::popcount(last.changes);
        if (distinct == keys.size())
        {
            if constexpr (Reversed)
            {
                alphabet_.assign(keys.rbegin(), keys.rend());
            }
            else
            {
                alphabet_.assign(keys.begin(), keys.end());
            }
            return;
        }
        alphabet_.resize(distinct);
        run_ends_.resize(distinct);
        std::size_t rank = 0;
        alphabet_[0] = Reversed ? keys.back() : keys.front();
        for (std::size_t pos = 1; pos < keys.size(); pos += 32)
        {
            auto changes = ordered_blocks_[pos / 32].changes;
            if (changes == std::numeric_limits<Index>::max())
            {
                // 全て境目のブロックでは、次の 32 個の終了位置とキーを続けて書ける。
                for (std::size_t i = 0; i < 32; ++i)
                {
                    const auto offset = pos + i;
                    run_ends_[rank + i] = static_cast<Index>(offset);
                    alphabet_[rank + i + 1] = keys[Reversed ? keys.size() - 1 - offset : offset];
                }
                rank += 32;
                continue;
            }
            while (changes != 0)
            {
                const auto offset = pos + std::countr_zero(changes);
                run_ends_[rank] = static_cast<Index>(offset);
                alphabet_[++rank] = keys[Reversed ? keys.size() - 1 - offset : offset];
                changes &= changes - 1;
            }
        }
        run_ends_[rank] = static_cast<Index>(keys.size());
    }

    std::vector<Index> BuildDenseRanks(std::span<const Key> keys, Key minimum, std::size_t span)
        requires kCanIndexKeys
    {
        std::vector<Index> ranks(keys.size());
        std::vector<Index> table(span + 2);
        for (Index i = 0; i < keys.size(); ++i)
        {
            table[KeyDistance(minimum, keys[i])] = i + 1;
        }
        alphabet_.reserve(span + 1);
        for (auto &entry : table)
        {
            const auto representative = entry;
            entry = static_cast<Index>(alphabet_.size());
            if (representative != 0)
            {
                alphabet_.push_back(keys[representative - 1]);
            }
        }
        for (Index i = 0; i < keys.size(); ++i)
        {
            ranks[i] = table[KeyDistance(minimum, keys[i])];
        }
        // 小さな表はそのまま各整数の lower_bound として使える。
        if (span < (1U << 16))
        {
            rank_cuts_ = std::move(table);
        }
        return ranks;
    }

    static void RadixSort(std::span<const Key> keys, Key minimum, std::uint64_t span,
                          std::vector<Index> &order, std::vector<Index> &scratch)
        requires kCanIndexKeys
    {
        constexpr int kBits = 8;
        constexpr unsigned kMask = (1U << kBits) - 1;
        const auto passes = (std::bit_width(span) + kBits - 1) / kBits;
        // 各桁の度数を1回の走査で求め、下位の桁から添字を安定に並べる。
        std::array<std::array<Index, kMask + 1>, 64 / kBits> positions{};
        for (const auto i : order)
        {
            auto offset = KeyDistance(minimum, keys[i]);
            for (int pass = 0; pass < passes; ++pass)
            {
                ++positions[pass][offset & kMask];
                offset >>= kBits;
            }
        }
        for (int pass = 0; pass < passes; ++pass)
        {
            auto &next = positions[pass];
            Index prefix = 0;
            for (auto &count : next)
            {
                prefix += std::exchange(count, prefix);
            }
            for (const auto i : order)
            {
                const auto offset = KeyDistance(minimum, keys[i]);
                scratch[next[(offset >> (pass * kBits)) & kMask]++] = i;
            }
            order.swap(scratch);
        }
    }

    std::vector<Index> BuildIntegerRanks(std::span<const Key> keys)
        requires kCanIndexKeys
    {
        if (std::is_sorted(keys.begin(), keys.end()))
        {
            BuildOrdered<false>(keys);
            return {};
        }
        if (std::is_sorted(keys.rbegin(), keys.rend()))
        {
            BuildOrdered<true>(keys);
            return {};
        }
        // 先頭と異なる最初のキーを探す。定数列は BuildRanks で処理済み。
        const auto second = std::find_if(keys.begin() + 1, keys.end(), [&](Key key)
        {
            return key != keys.front();
        });
        const auto a = keys.front(), b = *second;
        if (std::all_of(second + 1, keys.end(), [a, b](Key key) { return key == a || key == b; }))
        {
            const Key high = std::max(a, b);
            alphabet_ = {std::min(a, b), high};
            std::vector<Index> ranks(keys.size());
            for (Index i = 0; i < keys.size(); ++i)
            {
                ranks[i] = keys[i] == high;
            }
            return ranks;
        }
        const auto minimum = *std::min_element(keys.begin(), keys.end());
        const auto maximum = *std::max_element(keys.begin(), keys.end());
        const auto span = KeyDistance(minimum, maximum);
        if (span < std::min<std::size_t>(keys.size(), 1U << 20))
        {
            return BuildDenseRanks(keys, minimum, static_cast<std::size_t>(span));
        }

        // 先頭のキーが大半を占める場合は、そのキーの代表1個と例外だけを並べる。
        std::vector<Index> order;
        const auto quarter = keys.size() / 4;
        if (keys[quarter] == keys.front() && keys[2 * quarter] == keys.front() && keys[3 * quarter] == keys.front())
        {
            order.push_back(0);
            for (Index i = 1; i < keys.size(); ++i)
            {
                if (keys[i] != keys.front())
                {
                    if (order.size() > keys.size() / 8)
                    {
                        order.clear();
                        break;
                    }
                    order.push_back(i);
                }
            }
        }
        if (order.empty())
        {
            order.resize(keys.size());
            std::iota(order.begin(), order.end(), Index{0});
        }

        std::vector<Index> ranks(order.size());
        // 小さい列では度数表を初期化せず、定数個以下の添字だけを比較ソートする。
        if (order.size() < 256)
        {
            std::sort(order.begin(), order.end(), [&](Index i, Index j) { return keys[i] < keys[j]; });
        }
        else
        {
            RadixSort(keys, minimum, span, order, ranks);
        }
        ranks.resize(keys.size());
        alphabet_.reserve(order.size());
        alphabet_.push_back(keys[order.front()]);
        for (const auto index : order)
        {
            if (keys[index] != alphabet_.back())
            {
                alphabet_.push_back(keys[index]);
            }
            ranks[index] = static_cast<Index>(alphabet_.size() - 1);
        }
        if (order.size() < keys.size())
        {
            for (Index i = 1; i < keys.size(); ++i)
            {
                if (keys[i] == keys.front())
                {
                    ranks[i] = ranks.front();
                }
            }
        }
        return ranks;
    }

    std::vector<Index> BuildRanks(std::span<const Key> keys)
    {
        if constexpr (kCanIndexKeys || std::same_as<Key, bool>)
        {
            if (std::equal(keys.begin() + 1, keys.end(), keys.begin()))
            {
                alphabet_.push_back(keys.front());
                return {};
            }
            if constexpr (std::same_as<Key, bool>)
            {
                alphabet_ = {false, true};
                return {keys.begin(), keys.end()};
            }
            else
            {
                return BuildIntegerRanks(keys);
            }
        }
        else
        {
            alphabet_.assign(keys.begin(), keys.end());
            std::sort(alphabet_.begin(), alphabet_.end());
            alphabet_.erase(std::unique(alphabet_.begin(), alphabet_.end()), alphabet_.end());
            if (alphabet_.size() == 1)
            {
                return {};
            }

            std::vector<Index> ranks(keys.size());
            for (Index i = 0; i < keys.size(); ++i)
            {
                ranks[i] = static_cast<Index>(LowerRank(keys[i]));
            }
            return ranks;
        }
    }

    std::size_t NarrowHeight(const std::vector<Index> &ranks, std::span<Index> frequencies, bool &small_counts) const
        requires kCanNarrow
    {
        for (const auto rank : ranks)
        {
            ++frequencies[rank];
        }
        // 累積前の各頻度の論理和から、2ビットでは足りないキーの有無も調べる。
        Index frequency_bits = frequencies.front();
        for (std::size_t i = 1; i < alphabet_.size(); ++i)
        {
            frequency_bits |= frequencies[i];
            frequencies[i] += frequencies[i - 1];
        }
        small_counts = frequency_bits <= kMaxMultiplicity;
        // 最下段の0側は常に1種類。上の段では順位の幅が2倍ずつに増える。
        std::size_t height = 1;
        for (std::size_t width = 2; width < alphabet_.size(); width *= 2)
        {
            for (std::size_t first = 0; first + width < alphabet_.size(); first += 2 * width)
            {
                // 上限の順位は節点の末尾以下。基準にできる最大のキーは末尾から2番目。
                // 0側の全要素が最小キーでも、基準との差の合計が32ビットに収まればよい。
                const auto count = frequencies[first + width - 1] - (first == 0 ? 0 : frequencies[first - 1]);
                const auto last = std::min(first + 2 * width, alphabet_.size()) - 2;
                const auto span = KeyDistance(alphabet_[first], alphabet_[last]);
                if (span > std::numeric_limits<Index>::max() / count)
                {
                    return height;
                }
            }
            ++height;
        }
        return height;
    }

    void BuildTailCounts(std::span<const Index> ranks)
    {
        const auto n = ranks.size();
        PackedCounts counts = 0;
        const auto bit = [&](std::size_t i)
        {
            return static_cast<std::uint8_t>((ranks[i] & (kPackedWidth - 1)) * kDigitBits);
        };
        std::size_t i = 0;
        for (; i + 4 <= n; i += 4)
        {
            const auto a = bit(i), b = bit(i + 1), c = bit(i + 2), d = bit(i + 3);
            tail_counts_[i / 4] = {counts, {a, b, c, d}};
            counts += ((PackedCounts{1} << a) + (PackedCounts{1} << b))
                    + ((PackedCounts{1} << c) + (PackedCounts{1} << d));
        }
        tail_counts_.back().base = counts;
        for (; i < n; ++i)
        {
            tail_counts_.back().shift[i % 4] = bit(i);
        }
    }

    template <bool UseKeys>
    void BuildLevels(std::vector<Index> ranks, std::span<const Sum> weights)
    {
        const auto n = ranks.size();
        const int height = std::bit_width(alphabet_.size() - 1);
        height_ = static_cast<std::uint8_t>(height);
        std::vector<Index> next_ranks(height == 1 ? 0 : n);
        std::vector<Stored> ordered, next_weights;
        if constexpr (UseKeys)
        {
            bool small_counts = false;
            narrow_height_ = height == 1 ? 1 : NarrowHeight(ranks, next_ranks, small_counts);
            // 境界探索の段数が多く、下位4段をまとめてたどれる場合だけ個数表を作る。
            if (small_counts && height >= kPackedMinHeight && narrow_height_ >= kPackedHeight)
            {
                tail_counts_.resize(n / 4 + 1);
                suffix_ = kPackedHeight;
            }
        }
        else if (height > 1)
        {
            ordered.reserve(n);
            for (const auto &weight : weights)
            {
                ordered.push_back(Pack(weight));
            }
            next_weights.resize(n);
        }
        levels_.reserve(height);
        for (int shift = height - 1;; --shift)
        {
            if constexpr (UseKeys)
            {
                if (shift + 1 == kPackedHeight && !tail_counts_.empty())
                {
                    BuildTailCounts(ranks);
                }
            }
            auto &level = levels_.emplace_back(n);
            for (std::size_t block = 0; block + 1 < level.words.size(); ++block)
            {
                const std::size_t start = block * 64;
                const std::size_t count = std::min<std::size_t>(64, n - start);
                std::uint64_t word = 0;
                if (count == 64)
                {
                    // 32個ずつ詰めてから合わせると、順位のまま32ビット単位で処理できる。
                    Index low = 0, high = 0;
                    for (unsigned bit = 0; bit < 32; ++bit)
                    {
                        low |= ((ranks[start + bit] >> shift) & 1U) << bit;
                        high |= ((ranks[start + 32 + bit] >> shift) & 1U) << bit;
                    }
                    word = low | (std::uint64_t{high} << 32);
                }
                else
                {
                    for (std::size_t bit = 0; bit < count; ++bit)
                    {
                        word |= static_cast<std::uint64_t>((ranks[start + bit] >> shift) & 1) << bit;
                    }
                }
                // 0側の前方和を直接引けるように、0の位置を1ビットで記録する。
                level.words[block] = ~word;
                level.zeros_before[block + 1] = level.zeros_before[block] + static_cast<Index>(count) - std::popcount(word);
            }
            level.zeros = level.zeros_before.back();

            const auto partition = [&]<bool Bottom = false, class Prefix>(std::vector<Prefix> &prefix)
            {
                prefix.resize(level.zeros + 1);
                Stored cumulative{};
                std::size_t zero = 0, one = level.zeros;
                // 各語の下位ビットから読み、0と1をそれぞれ元の順序で書き出す。
                for (std::size_t block = 0; block + 1 < level.words.size(); ++block)
                {
                    const std::size_t start = block * 64;
                    auto ones = ~level.words[block];
                    const int padding = static_cast<int>(64 - std::min<std::size_t>(64, n - start));
                    auto zero_bits = ~ones & (~std::uint64_t{0} >> padding);
                    while (zero_bits != 0)
                    {
                        const auto i = start + std::countr_zero(zero_bits);
                        if constexpr (UseKeys)
                        {
                            cumulative = Add(cumulative, static_cast<Stored>(alphabet_[ranks[i]]));
                            prefix[zero + 1] = static_cast<Prefix>(cumulative);
                        }
                        else
                        {
                            if (Bottom && height == 1)
                            {
                                cumulative = Add(cumulative, Pack(weights[i]));
                            }
                            else
                            {
                                cumulative = Add(cumulative, ordered[i]);
                            }
                            prefix[zero + 1] = cumulative;
                            if constexpr (!Bottom)
                            {
                                next_weights[zero] = ordered[i];
                            }
                        }
                        if constexpr (!Bottom)
                        {
                            next_ranks[zero] = ranks[i];
                        }
                        ++zero;
                        zero_bits &= zero_bits - 1;
                    }
                    while (!Bottom && ones != 0)
                    {
                        const auto i = start + std::countr_zero(ones);
                        if constexpr (!UseKeys)
                        {
                            next_weights[one] = ordered[i];
                        }
                        next_ranks[one++] = ranks[i];
                        ones &= ones - 1;
                    }
                }
            };
            if (shift == 0)
            {
                // 最下段では次の列を作らない。キーが重みなら、0側は1種類なので個数だけで足りる。
                if constexpr (!UseKeys)
                {
                    partition.template operator()<true>(level.zero_prefix);
                }
                break;
            }
            if constexpr (UseKeys)
            {
                if (static_cast<std::size_t>(shift) < narrow_height_)
                {
                    partition(level.narrow_prefix);
                }
                else
                {
                    partition(level.zero_prefix);
                }
            }
            else
            {
                partition(level.zero_prefix);
                ordered.swap(next_weights);
            }
            ranks.swap(next_ranks);
        }
    }

    template <class Prefix>
    Stored PrefixDifference(const std::vector<Prefix> &prefix, std::size_t left, std::size_t right, std::size_t bound) const
    {
        if constexpr (std::same_as<Prefix, Stored>)
        {
            return Subtract(prefix[right], prefix[left]);
        }
        else
        {
            // 基準キー×個数から、各キーが基準より小さい分を引く。
            // NarrowHeight で差の範囲を調べたので、下位32ビットだけで差が分かる。
            const Stored pivot = static_cast<Stored>(alphabet_[bound - 1]) * (right - left);
            const auto low = prefix[right] - prefix[left];
            return pivot - static_cast<Index>(pivot - low);
        }
    }

    template <bool UseKeys>
    Stored ZeroSum(const Level &level, std::size_t left, std::size_t right, std::size_t bound) const
    {
        if constexpr (UseKeys)
        {
            if (!level.narrow_prefix.empty())
            {
                return PrefixDifference(level.narrow_prefix, left, right, bound);
            }
        }
        return PrefixDifference(level.zero_prefix, left, right, bound);
    }

    Stored BottomSum(const Level &level, std::size_t left, std::size_t right, std::size_t bound) const
    {
        if constexpr (kCanNarrow)
        {
            if (narrow_height_ != 0)
            {
                return static_cast<Stored>(alphabet_[bound - 1]) * (right - left);
            }
        }
        return Subtract(level.zero_prefix[right], level.zero_prefix[left]);
    }

    // 下位4段の入口では区間内の全順位が上位ビットを共有する。
    // 2ビットずつの各桁に入る個数は3以下なので、前方和の差に桁上がりはない。
    // 全体の前方和が32ビットで一周していても差を取れば区間の各個数を復元できる。
    template <unsigned Height, class Predicate>
    KeyPrefix PackedBoundary(PackedCounts counts, std::size_t rank, Partial accepted, Predicate &pred) const
        requires kCanNarrow
    {
        constexpr std::size_t width = std::size_t{1} << (Height - 1);
        const auto split = rank + width;
        if (split < alphabet_.size())
        {
            Partial through = accepted;
            for (std::size_t i = 0; i < width; ++i)
            {
                const auto freq = (counts >> (i * kDigitBits)) & kMaxMultiplicity;
                through.first += freq;
                through.second += static_cast<Stored>(alphabet_[rank + i]) * freq;
            }
            const CountSum candidate = Export(through);
            const bool go = std::invoke(pred, alphabet_[split - 1], candidate);
            rank = go ? split : rank;
            accepted.first = go ? through.first : accepted.first;
            accepted.second = go ? through.second : accepted.second;
            counts = go ? counts >> (width * kDigitBits) : counts;
        }
        if constexpr (Height == 1)
        {
            return {alphabet_[rank], Export(accepted)};
        }
        else
        {
            return PackedBoundary<Height - 1>(counts, rank, accepted, pred);
        }
    }

    template <class Predicate>
    KeyPrefix FinalBoundary(std::size_t left, std::size_t right, std::size_t rank,
                            const Partial &accepted, Predicate &pred) const
        requires kCanNarrow
    {
        // 候補が2種類なら、小さいキーを含めてよいかだけを判定する。
        if (rank + 1 < alphabet_.size())
        {
            const auto &level = levels_.back();
            const auto a = level.rank_zero(left);
            const auto b = level.rank_zero(right);
            const auto sum = static_cast<Stored>(alphabet_[rank]) * (b - a);
            const auto next = Export({accepted.first + (b - a), Add(accepted.second, sum)});
            if (std::invoke(pred, alphabet_[rank], next))
            {
                return {alphabet_[rank + 1], next};
            }
        }
        return {alphabet_[rank], Export(accepted)};
    }

    void Swap(WeightedWaveletMatrix &other) noexcept
    {
        alphabet_.swap(other.alphabet_);
        total_prefix_.swap(other.total_prefix_);
        levels_.swap(other.levels_);
        rank_cuts_.swap(other.rank_cuts_);
        run_ends_.swap(other.run_ends_);
        ordered_blocks_.swap(other.ordered_blocks_);
        std::swap(size_, other.size_);
        std::swap(rank_step_, other.rank_step_);
        std::swap(rank_shift_, other.rank_shift_);
        std::swap(reversed_, other.reversed_);
        tail_counts_.swap(other.tail_counts_);
        std::swap(suffix_, other.suffix_);
        std::swap(height_, other.height_);
        std::swap(narrow_height_, other.narrow_height_);
    }

#ifndef SKIP_RUNTIME_CHECKS
    [[noreturn]] static void ThrowOutOfRange(const char *message)
    {
        throw std::out_of_range(message);
    }
#endif

    void CheckRange(std::size_t left, std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size())
        {
            ThrowOutOfRange("WeightedWaveletMatrix: invalid range");
        }
#else
        (void)left;
        (void)right;
#endif
    }

    Stored Total(std::size_t left, std::size_t right) const
    {
        if constexpr (std::integral<Stored>)
        {
            if (total_prefix_.size() == 1)
            {
                return static_cast<Stored>(total_prefix_.front() * (right - left));
            }
        }
        return Subtract(total_prefix_[right], total_prefix_[left]);
    }

    static Stored Pack(const Sum &value)
    {
        return static_cast<Stored>(value);
    }

    static Sum Unpack(const Stored &value)
    {
        if constexpr (std::is_integral_v<Sum> && std::is_signed_v<Sum>)
        {
            return std::bit_cast<Sum>(value);
        }
        else
        {
            return value;
        }
    }

    static Stored Add(const Stored &a, const Stored &b)
    {
        return static_cast<Stored>(a + b);
    }

    static Stored Subtract(const Stored &a, const Stored &b)
    {
        return static_cast<Stored>(a - b);
    }

    template <bool Inclusive>
    CountSum CountBelow(std::size_t left, std::size_t right, const Key &key) const
    {
        CheckRange(left, right);
        if (left == right)
        {
            return {};
        }
        if constexpr (kCanIndexKeys)
        {
            if constexpr (Inclusive)
            {
                if (alphabet_.back() <= key)
                {
                    return {right - left, Unpack(Total(left, right))};
                }
                if (key < alphabet_.front())
                {
                    return {};
                }
            }
            else
            {
                if (key <= alphabet_.front())
                {
                    return {};
                }
                if (alphabet_.back() < key)
                {
                    return {right - left, Unpack(Total(left, right))};
                }
            }
        }
        if constexpr (kCanNarrow)
        {
            if (CanScan(left, right))
            {
                return Export(ScanValues(left, right, [&](Key x) { return Inclusive ? x <= key : x < key; }));
            }
        }
        const auto rank = InteriorRank<Inclusive>(key);
        if constexpr (kCanIndexKeys)
        {
            if (levels_.empty())
            {
                return Export(OrderedBelow(left, right, rank));
            }
            return Export(BelowFrom(left, right, rank, 0));
        }
        else
        {
            return Export(Below(left, right, rank));
        }
    }

    [[nodiscard]] std::size_t LowerRank(const Key &key) const
    {
        if constexpr (kCanIndexKeys)
        {
            if (key <= alphabet_.front())
            {
                return 0;
            }
            if (alphabet_.back() < key)
            {
                return alphabet_.size();
            }
        }
        return InteriorRank<false>(key);
    }

    // 整数キーの上下端は呼び出し側で処理済み。
    template <bool Upper>
    [[nodiscard]] std::size_t InteriorRank(const Key &key) const
    {
        if constexpr (kCanIndexKeys)
        {
            if (alphabet_.size() == 2)
            {
                return 1;
            }
            if (KeyOffset(alphabet_.back()) == alphabet_.size() - 1)
            {
                return static_cast<std::size_t>(KeyOffset(key)) + static_cast<unsigned>(Upper);
            }
            if (rank_step_ != 0)
            {
                // 未満を数えるときは、呼び出し側で key > 最小キー を確認済み。
                const auto offset = KeyOffset(key) - static_cast<unsigned>(!Upper);
                return static_cast<std::size_t>(offset / rank_step_) + 1;
            }
        }
        return SearchRank<Upper>(key);
    }

    template <bool Upper>
    [[nodiscard]] std::size_t SearchRank(const Key &key) const
    {
        auto first = alphabet_.begin(), last = alphabet_.end();
        if constexpr (kCanIndexKeys)
        {
            // 探索対象の両端は呼び出し側で判定してある。
            Index first_rank = 1;
            auto count = static_cast<Index>(alphabet_.size()) - 2;
            if (!rank_cuts_.empty())
            {
                const auto bucket = static_cast<std::size_t>(KeyOffset(key) >> rank_shift_);
                if (rank_shift_ == 0)
                {
                    return rank_cuts_[bucket + static_cast<unsigned>(Upper)];
                }
                first_rank = rank_cuts_[bucket];
                count = rank_cuts_[bucket + 1] - first_rank;
            }
            if (levels_.empty() || rank_cuts_.empty())
            {
                // 下半分と上半分のどちらへ進んでも、残す候補は floor(count / 2) 個。
                // 偶数個で上側へ進むときは、真と判定済みの中央も先頭に残す。
                while (count != 0)
                {
                    const auto half = count / 2;
                    const auto take = first_rank + (count - half);
                    const auto pivot = alphabet_[first_rank + half];
                    first_rank = (Upper ? pivot <= key : pivot < key) ? take : first_rank;
                    count = half;
                }
                return first_rank;
            }
            first += first_rank;
            last = first + count;
        }
        if constexpr (Upper)
        {
            return static_cast<std::size_t>(std::upper_bound(first, last, key) - alphabet_.begin());
        }
        else
        {
            return static_cast<std::size_t>(std::lower_bound(first, last, key) - alphabet_.begin());
        }
    }

    static CountSum Export(const Partial &value)
    {
        return {value.first, Unpack(value.second)};
    }

    CountSum RankBand(std::size_t left, std::size_t right, std::size_t low, std::size_t high) const
    {
        if (low == high)
        {
            return {};
        }
        if constexpr (std::is_integral_v<Stored>)
        {
            if (low != 0 && high != alphabet_.size() && !levels_.empty())
            {
                return Export(Between(left, right, low, high));
            }
        }
        const auto a = Below(left, right, low);
        const auto b = Below(left, right, high);
        return {b.first - a.first, Unpack(Subtract(b.second, a.second))};
    }

    // narrow_height_ が正なら、全要素でキーと重みが一致している。
    // 短い区間では元の前方和の差からキーと重みの両方を読み出す。
    bool CanScan(std::size_t left, std::size_t right) const noexcept
    {
        return right - left <= kScanLimit && narrow_height_ != 0;
    }

    template <class Predicate>
    Partial ScanValues(std::size_t left, std::size_t right, Predicate pred) const
        requires kCanNarrow
    {
        Partial answer{};
        for (auto i = left; i < right; ++i)
        {
            const Stored value = total_prefix_[i + 1] - total_prefix_[i];
            const bool take = pred(static_cast<Key>(value));
            answer.first += take;
            answer.second += take ? value : 0;
        }
        return answer;
    }

    template <class Predicate>
    KeyPrefix OrderedPartition(std::size_t left, std::size_t right, Predicate &pred) const
    {
        if constexpr (std::integral<Stored>)
        {
            if (total_prefix_.size() == 1)
            {
                const CountSum all{right - left, Unpack(static_cast<Stored>(total_prefix_.front() * (right - left)))};
                if (std::invoke(pred, alphabet_.front(), all))
                {
                    return {std::nullopt, all};
                }
                return {alphabet_.front(), {}};
            }
        }
        if (alphabet_.empty())
        {
            return {};
        }
        const CountSum all{right - left, Unpack(Subtract(total_prefix_[right], total_prefix_[left]))};
        if (std::invoke(pred, alphabet_.back(), all))
        {
            return {std::nullopt, all};
        }
        if (alphabet_.size() == 2)
        {
            const CountSum low = Export(OrderedBelow(left, right, 1));
            if (std::invoke(pred, alphabet_.front(), low))
            {
                return {alphabet_.back(), low};
            }
            return {alphabet_.front(), {}};
        }
        if (alphabet_.size() <= 256)
        {
            return StepBoundary(pred, [&](std::size_t mid) { return OrderedBelow(left, right, mid + 1); });
        }
        // 降順では区間の左端、昇順では右端だけが動く。
        // 探索中はキーが2種類以上あるので、重みの前方和は省略されていない。
        const bool reverse = reversed_;
        return BinaryBoundary(pred, [&](std::size_t mid)
        {
            const std::size_t end = run_ends_.empty() ? mid + 1 : run_ends_[mid];
            const auto first = reverse ? std::clamp(size() - end, left, right) : left;
            const auto last = reverse ? right : std::clamp(end, left, right);
            return Partial{last - first, Subtract(total_prefix_[last], total_prefix_[first])};
        });
    }

    // 最大キーは既に棄却済み。受理できるキーの種類数を上位ビットから確定する。
    // 毎回の判定に不要な集計値を途中で保持せず、最後に受理部分だけをまとめて求める。
    template <class Predicate, class PrefixAt>
    KeyPrefix StepBoundary(Predicate &pred, PrefixAt prefix_at) const
    {
        std::size_t accepted = 0;
        for (auto step = std::bit_floor(alphabet_.size() - 1); step != 0; step >>= 1)
        {
            const auto count = accepted + step;
            if (count < alphabet_.size())
            {
                const auto candidate = Export(prefix_at(count - 1));
                accepted = std::invoke(pred, alphabet_[count - 1], candidate) ? count : accepted;
            }
        }
        return {alphabet_[accepted], accepted == 0 ? CountSum{} : Export(prefix_at(accepted - 1))};
    }

    // 最大キーが既に棄却された場合、全体のキー順で最初に棄却されるキーを求める。
    template <class Predicate, class PrefixAt>
    KeyPrefix BinaryBoundary(Predicate &pred, PrefixAt prefix_at) const
    {
        Partial accepted{};
        std::size_t first = 0, last = alphabet_.size() - 1;
        while (first < last)
        {
            const auto mid = (first + last) / 2;
            const auto part = prefix_at(mid);
            const CountSum candidate = Export(part);
            if (std::invoke(pred, alphabet_[mid], candidate))
            {
                accepted = part;
                first = mid + 1;
            }
            else
            {
                last = mid;
            }
        }
        return {alphabet_[first], Export(accepted)};
    }

    Partial OrderedBelow(std::size_t left, std::size_t right, std::size_t limit) const
    {
        const std::size_t end = run_ends_.empty() ? limit : run_ends_[limit - 1];
        if (reversed_)
        {
            left = std::clamp(size() - end, left, right);
        }
        else
        {
            right = std::clamp(end, left, right);
        }
        // 0 < limit < キーの種類数 なので、定数列用の格納形式ではない。
        return {right - left, Subtract(total_prefix_[right], total_prefix_[left])};
    }

    Partial Below(std::size_t left, std::size_t right, std::size_t limit) const
    {
        if (limit == 0)
        {
            return {};
        }
        if (limit == alphabet_.size())
        {
            return {right - left, Total(left, right)};
        }
        if (levels_.empty())
        {
            return OrderedBelow(left, right, limit);
        }
        return BelowFrom(left, right, limit, 0);
    }

    Partial Between(std::size_t left, std::size_t right, std::size_t low, std::size_t high) const
    {
        // 二つの上限が同じ子を選ぶ間は、重み和の差を取ると寄与が消える。
        auto shift = levels_.size();
        const auto differing_bits = static_cast<std::size_t>(std::bit_width(low ^ high));
        const auto common_levels = shift - differing_bits;
        for (const auto &level : std::span(levels_).first(common_levels))
        {
            const auto left_zero = level.rank_zero(left);
            const auto right_zero = level.rank_zero(right);
            if ((low >> --shift) & 1)
            {
                left = level.zeros + (left - left_zero);
                right = level.zeros + (right - right_zero);
            }
            else
            {
                left = left_zero;
                right = right_zero;
            }
            if (left == right)
            {
                return {};
            }
        }
        const auto below_low = BelowFrom(left, right, low, common_levels);
        const auto below_high = BelowFrom(left, right, high, common_levels);
        return {below_high.first - below_low.first, Subtract(below_high.second, below_low.second)};
    }

    Partial BelowFrom(std::size_t left, std::size_t right, std::size_t limit, std::size_t first_level) const
    {
        // キーと重みが異なる列では、各段で前方和の型を調べる必要がない。
        if constexpr (kCanNarrow)
        {
            if (narrow_height_ != 0)
            {
                return BelowFrom<true>(left, right, limit, first_level);
            }
        }
        return BelowFrom<false>(left, right, limit, first_level);
    }

    template <bool UseKeys>
    Partial BelowFrom(std::size_t left, std::size_t right, std::size_t limit, std::size_t first_level) const
    {
        // 最後の1より下のビットでは、個数も重み和も増えない。
        const auto last_bit = static_cast<std::size_t>(std::countr_zero(limit));
        const auto last_level = levels_.size() - last_bit;
        if (first_level >= last_level)
        {
            return {};
        }
        Partial result{};
        auto level_index = levels_.size() - first_level;
        for (const auto &level : std::span(levels_).subspan(first_level, last_level - first_level - 1))
        {
            const auto shift = --level_index;
            const auto left_zero = level.rank_zero(left);
            const auto right_zero = level.rank_zero(right);
            if ((limit >> shift) & 1)
            {
                result.first += right_zero - left_zero;
                result.second = Add(result.second, ZeroSum<UseKeys>(level, left_zero, right_zero, limit));
                left = level.zeros + (left - left_zero);
                right = level.zeros + (right - right_zero);
            }
            else
            {
                left = left_zero;
                right = right_zero;
            }
            if (left == right)
            {
                return result;
            }
        }
        // 最後は0側の寄与を足すだけで、次の区間は求めなくてよい。
        const auto &last = levels_[last_level - 1];
        const auto left_zero = last.rank_zero(left);
        const auto right_zero = last.rank_zero(right);
        result.first += right_zero - left_zero;
        const auto sum = UseKeys && last_bit == 0 ? BottomSum(last, left_zero, right_zero, limit)
                                                  : ZeroSum<UseKeys>(last, left_zero, right_zero, limit);
        result.second = Add(result.second, sum);
        return result;
    }
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


// Library: DataStructure/Sparse_Table.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（数学的構成）: https://info.atcoder.jp/entry/algorithm_lectures/sparse_table
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/sparse_table.md
//
// API一覧
// [SparseTable<T, Op>]
// SparseTable(vector<T>={}, identity=T{}, op=Op{}): 静的列を構築。O(n log(n+1)+1)時間・領域。
// Op(a,b)はconst呼出可能かつ結合的かつべき等、identityは左右の単位元。可換性は不要。 演算/コピーをO(1)とする。
// size()/empty(): 要素数/空か。get(i): const T&（T=boolは値）。prod(l,r): 半開区間[l,r)の積。all_prod(): 全積。O(1)。
// prodの空区間・空列の全積はidentity。参照はassign/clear/交換/移動で無効になり得る。添字は0始まり。
// max_right(l,pred)/min_left(r,pred): predが真の最大右端/最小左端。O(log(n+1))。pred(identity)==trueと境界の単調性が前提。
// values(): 元の列をコピー、O(n+1)。assign(vector<T>): 再構築。O(旧n log(旧n+1)+n log(n+1)+1)。点更新は行わない。
// clear()/swap(other): 空へ戻す/内容交換。O(旧n log(旧n+1)+1)/O(1)。コピーは独立、移動元は空。演算等の例外時は内容の強い保証なし。
// SIMD: 32bit以下の整数（bool以外）の構築に条件付きAVX2経路。SIRKIT_DISABLE_SIMDで専用経路とCPU判定を除く。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SPARSE_TABLE_DEFINED
#define SIRKIT_SPARSE_TABLE_DEFINED
template<class T, class Op>
class SparseTable {
    [[no_unique_address]] Op op_;
    T identity_;
    std::vector<std::vector<T>> table_;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
#if defined(__GNUC__) && !defined(__clang__)
    [[gnu::target("avx2"), gnu::optimize("O3")]]
#else
    [[gnu::target("avx2")]]
#endif
    // 入出力は別々のvectorが所有する領域への非所有ポインタ。
    static void fill_row_avx2(T* target, const T* left, const T* right, std::size_t count, Op& op) {
        for (std::size_t i = 0; i < count; ++i) target[i] = T(op(left[i], right[i]));
    }
    static bool supports_avx2() noexcept {
        static const bool available = [] {
            __builtin_cpu_init();
            return __builtin_cpu_supports("avx2") != 0;
        }();
        return available;
    }
#endif
    void check_range(std::size_t l, std::size_t r) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (l > r || r > size()) throw std::out_of_range("SparseTable: range");
#else
        (void)l; (void)r;
#endif
    }
    T range_unchecked(std::size_t l, std::size_t r) const {
        if (l == r) return identity_;
        const auto k = std::bit_width(r - l) - 1;
        const auto width = std::size_t{1} << k;
        return op_(table_[k][l], table_[k][r - width]);
    }
public:
    using const_reference = typename std::vector<T>::const_reference;
    explicit SparseTable(const std::vector<T>& values = {}, const T& identity = T{}, Op op = Op{})
        : op_(std::move(op)), identity_(identity) {
        const auto n = values.size();
        if (!n) return;
        table_.reserve(std::bit_width(n));
        table_.push_back(values);
        for (std::size_t width = 2; width <= n;) {
            const auto half = width / 2;
            const auto count = n - width + 1;
            std::vector<T> row;
            bool filled = false;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
            using Result = decltype(op_(std::declval<const std::vector<T>&>()[std::size_t{}],
                                        std::declval<const std::vector<T>&>()[std::size_t{}]));
            if constexpr (std::is_integral_v<T> && !std::is_same_v<T, bool> && sizeof(T) <= 4 &&
                          std::is_same_v<std::remove_cvref_t<Result>, T>) {
                if (count >= 256 && supports_avx2()) {
                    row = std::vector<T>(count, identity_);
                    const auto& previous = table_.back();
                    fill_row_avx2(row.data(), previous.data(), previous.data() + half, count, op_);
                    filled = true;
                }
            }
#endif
            if (!filled) {
                row.reserve(count);
                const auto& previous = table_.back();
                for (std::size_t i = 0; i < count; ++i) row.emplace_back(op_(previous[i], previous[i + half]));
            }
            table_.push_back(std::move(row));
            if (width > n / 2) break;
            width *= 2;
        }
    }
    SparseTable(const SparseTable&) = default;
    SparseTable& operator=(const SparseTable& other) {
        if (this != &other) { SparseTable replacement(other); swap(replacement); }
        return *this;
    }
    SparseTable(SparseTable&& other)
        : op_(other.op_), identity_(other.identity_), table_(std::move(other.table_)) {
        other.table_.clear();
    }
    SparseTable& operator=(SparseTable&& other) {
        if (this != &other) { SparseTable replacement(std::move(other)); swap(replacement); }
        return *this;
    }
    std::size_t size() const noexcept { return (table_.empty() ? 0 : table_.front().size()); }
    bool empty() const noexcept { return size() == 0; }
    const_reference get(std::size_t i) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= size()) throw std::out_of_range("SparseTable: index");
#endif
        return table_.front()[i];
    }
    T prod(std::size_t l, std::size_t r) const { check_range(l, r); return range_unchecked(l, r); }
    T all_prod() const { return range_unchecked(0, size()); }
    template<class Pred> std::size_t max_right(std::size_t l, Pred pred) const {
        check_range(l, l);
#ifndef SKIP_RUNTIME_CHECKS
        if (!pred(identity_)) throw std::invalid_argument("SparseTable: predicate(identity)");
#endif
        auto low = l, high = size();
        while (low < high) {
            const auto distance = high - low;
            const auto middle = low + distance / 2 + distance % 2;
            if (pred(range_unchecked(l, middle))) low = middle;
            else high = middle - 1;
        }
        return low;
    }
    template<class Pred> std::size_t min_left(std::size_t r, Pred pred) const {
        check_range(r, r);
#ifndef SKIP_RUNTIME_CHECKS
        if (!pred(identity_)) throw std::invalid_argument("SparseTable: predicate(identity)");
#endif
        std::size_t low = 0, high = r;
        while (low < high) {
            const auto middle = low + (high - low) / 2;
            if (pred(range_unchecked(middle, r))) high = middle;
            else low = middle + 1;
        }
        return low;
    }
    std::vector<T> values() const { return (table_.empty() ? std::vector<T>{} : table_.front()); }
    void assign(const std::vector<T>& values) { SparseTable replacement(values, identity_, op_); swap(replacement); }
    void clear() noexcept { table_.clear(); }
    void swap(SparseTable& other) noexcept(std::is_nothrow_swappable_v<Op> && std::is_nothrow_swappable_v<T>) {
        using std::swap;
        swap(op_, other.op_); swap(identity_, other.identity_);
        table_.swap(other.table_);
    }
};
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#if __has_include(<lottery.h>)
#include <lottery.h>
#else
#include <iostream>
#endif

namespace
{
using Matrix = sirkit::WeightedWaveletMatrix<std::int64_t>;

struct Minimum
{
    int operator()(int a, int b) const { return std::min(a, b); }
};

Matrix red, blue;
sirkit::SparseTable<int, Minimum> bag_sizes;

std::int64_t color_limit(const Matrix &matrix, std::size_t left, std::size_t right)
{
    const auto half = static_cast<std::int64_t>((right - left) / 2);
    const auto prefix = matrix.partition_prefix_by_key(left, right, [half](std::int64_t key, const Matrix::CountSum &sum)
    {
        return key * (static_cast<std::int64_t>(sum.first) - half) <= sum.second;
    });
    const auto [count, weight] = prefix.accepted;
    // 境界の直前では sum(min(a[i], k)) = weight + (区間長-count)*k。
    return weight / (static_cast<std::int64_t>(count) - half);
}
}

void init(int n, int, std::vector<int> x, std::vector<int> y)
{
    const std::vector<std::int64_t> red_counts(x.begin(), x.end()), blue_counts(y.begin(), y.end());
    red = Matrix(red_counts, red_counts);
    blue = Matrix(blue_counts, blue_counts);
    for (int i = 0; i < n; ++i)
    {
        x[i] += y[i];
    }
    bag_sizes = sirkit::SparseTable<int, Minimum>(x, std::numeric_limits<int>::max());
}

int max_prize(int left, int right)
{
    return static_cast<int>(std::min({
        static_cast<std::int64_t>(bag_sizes.prod(left, right + 1)),
        color_limit(red, left, right + 1),
        color_limit(blue, left, right + 1)}));
}

#if !__has_include(<lottery.h>)
int main()
{
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    int n = 0, q = 0;
    if (!(std::cin >> n >> q))
    {
        return 0;
    }
    std::vector<int> x(n), y(n);
    for (auto &count : x)
    {
        std::cin >> count;
    }
    for (auto &count : y)
    {
        std::cin >> count;
    }
    init(n, q, std::move(x), std::move(y));

    // 採点側は全クエリを送った後で回答を読む。送信中にこちらから書くとパイプが詰まる。
    std::vector<std::pair<int, int>> queries(q);
    for (auto &[left, right] : queries)
    {
        std::cin >> left >> right;
    }
    for (const auto &[left, right] : queries)
    {
        std::cout << max_prize(left, right) << '\n';
    }
}
#endif
