#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 925a0f807d68f63c069a88ffc4810f0a0fe8595d40d64a2a17fd1b82b360874f
// Verify: https://judge.yosupo.jp/problem/segment_add_get_min
// Submission: https://judge.yosupo.jp/submission/427851

// Library: DataStructure/Persistent_Li_Chao_Tree.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/persistent_li_chao_tree.md
//
// API一覧
// PersistentLiChaoTree<T>(coordinates): 照会するx座標を登録。重複はまとめる。Tは符号付き整数。
// Version{}: 直線を含まない初期版。各版は作成した木で使う。
// add_line(version,line): 直線を追加した版を作る。元の版も使える。償却O(log(n+1))時間・追加領域。
// add_segment(version,l,r,line): l<=x<rに直線を追加した版。l<=r。償却O(log²(n+1))時間・追加領域。
// get(version,x): xでの最小値をO(log(n+1))で返す。登録外のx、または有効な直線がない場合はnullopt。
// node_count(): 空き領域を除く保存済みの節点数。O(1)時間。
// snapshot(version): 指定した版だけを独立した木に移し、木と新しい版の組を返す。O(n+1)時間・領域。
// 元の木と各版はそのまま使える。過去の版が不要なら、返った木と版で置き換えられる。
// Line{slope,intercept}: y=slope*x+intercept。計算途中もTに収まること。nは登録した異なる座標数。
// 構築は入力数をmとして8/16/32/64ビット整数ならO(m+1)時間、その他はO(1+m log(m+1))時間。O(m+1)領域。
// コピーは座標・版ごとの情報を複製し、作成済みの節点を共有する。コピー後の更新は互いに独立。
//
// [同梱の基数ソート]
// [再利用作業領域]
// RadixSortWorkspace<T>(): boolを除く8/16/32/64bit整数用の再利用作業領域。
// sort(values): 符号付きも全域で安定昇順ソート。B=sizeof(T)としてO(Bn)、追加領域O(n)。
// sort(values,maximum): 同じ処理。全要素<=maximumが前提で、通常処理中に検査する。
// reserve(n): n要素分の作業領域を予約。capacity(): 現在の予約要素数。
// release(): 作業領域を解放する。sortはvaluesの容量・要素の保管先を変えない。
//
// [値の整列]
// RadixSort(values): 符号付きも全域で安定昇順ソート、O(sizeof(T)*n)時間・O(n)追加領域。
// RadixSort(values,maximum): 同じ処理。全要素<=maximumが前提（負の値・負のmaximumも可）。
// valuesの容量・要素の保管先は不変。型Tはboolを除く8/16/32/64bit整数。
//
// [添字の整列]
// RadixSortOrder(values): 昇順の元添字列を返す。同値は元の順、入力不変。
// boolを除く8/16/32/64bit整数。O(sizeof(T)*n)時間・O(n)追加領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#endif
#include <memory>
#include <optional>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RADIX_SORT_DETAIL_DEFINED
#define SIRKIT_RADIX_SORT_DETAIL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
template <class T>
concept RadixInteger = std::integral<T> && !std::same_as<T, bool> &&
    !std::is_const_v<T> && !std::is_volatile_v<T> &&
    (sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8) &&
    std::numeric_limits<std::make_unsigned_t<T>>::digits == sizeof(T) * 8;

template <RadixInteger T> struct RadixSortDetail {
    using Unsigned = std::make_unsigned_t<T>;
    static constexpr std::size_t bytes = sizeof(T);
    static constexpr std::size_t small_limit = 64;
    using Histogram = std::array<std::array<std::size_t, 256>, bytes>;

    static Unsigned key(T value) noexcept {
        Unsigned result = static_cast<Unsigned>(value);
        if constexpr (std::is_signed_v<T>) result ^= Unsigned{1} << (bytes * 8 - 1);
        return result;
    }
    template <bool HasMaximum> static void check(T value, [[maybe_unused]] T maximum) {
#ifndef SKIP_RUNTIME_CHECKS
        if constexpr (HasMaximum) {
            if (value > maximum) throw std::out_of_range("RadixSort: value exceeds maximum");
        }
#else
        (void)value;
#endif
    }
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
    // 順序と変動ビットを4要素ずつ求め、端数は標準の整数演算で処理する。
    template <bool HasMaximum>
    [[gnu::target("avx2")]]
    static Unsigned scan_avx2(const std::vector<T>& values, T maximum, bool& ordered, bool& reversed) {
        const auto first = std::bit_cast<std::int64_t>(values.front());
        const __m256i first_vector = _mm256_set1_epi64x(first);
        const __m256i sign = _mm256_set1_epi64x(std::numeric_limits<std::int64_t>::min());
        __m256i differences = _mm256_setzero_si256();
        __m256i greater = _mm256_setzero_si256(), less = _mm256_setzero_si256();
#ifndef SKIP_RUNTIME_CHECKS
        __m256i too_large = _mm256_setzero_si256();
        __m256i maximum_vector = _mm256_set1_epi64x(std::bit_cast<std::int64_t>(maximum));
        if constexpr (std::is_unsigned_v<T>) maximum_vector = _mm256_xor_si256(maximum_vector, sign);
#else
        (void)maximum;
#endif
        check<HasMaximum>(values.front(), maximum);
        std::size_t i = 1;
        for (; i + 4 <= values.size(); i += 4) {
            __m256i current = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(values.data() + i));
            __m256i previous = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(values.data() + i - 1));
            differences = _mm256_or_si256(differences, _mm256_xor_si256(current, first_vector));
            if constexpr (std::is_unsigned_v<T>) {
                current = _mm256_xor_si256(current, sign);
                previous = _mm256_xor_si256(previous, sign);
            }
            greater = _mm256_or_si256(greater, _mm256_cmpgt_epi64(previous, current));
            less = _mm256_or_si256(less, _mm256_cmpgt_epi64(current, previous));
#ifndef SKIP_RUNTIME_CHECKS
            if constexpr (HasMaximum)
                too_large = _mm256_or_si256(too_large, _mm256_cmpgt_epi64(current, maximum_vector));
#endif
        }
#ifndef SKIP_RUNTIME_CHECKS
        if constexpr (HasMaximum)
            if (!_mm256_testz_si256(too_large, too_large))
                throw std::out_of_range("RadixSort: value exceeds maximum");
#endif
        ordered = _mm256_testz_si256(greater, greater);
        reversed = _mm256_testz_si256(less, less);
        std::array<std::uint64_t, 4> lanes;
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(lanes.data()), differences);
        Unsigned different = lanes[0] | lanes[1] | lanes[2] | lanes[3];
        for (; i < values.size(); ++i) {
            check<HasMaximum>(values[i], maximum);
            ordered &= values[i - 1] <= values[i];
            reversed &= values[i - 1] >= values[i];
            different |= key(values[i]) ^ key(values.front());
        }
        return different;
    }
    static bool supports_avx2() noexcept {
        // コンパイラが初期化したCPU情報を参照する。
        return __builtin_cpu_supports("avx2");
    }
#endif
    template <bool HasMaximum>
    static Unsigned histogram(const std::vector<T>& values, Histogram& counts, T maximum, bool& ordered, bool& reversed) {
        if constexpr (bytes < 8) {
            counts = {};
            const Unsigned first = key(values.front());
            Unsigned different = 0;
            T previous = values.front();
            ordered = reversed = true;
            for (T value : values) {
                check<HasMaximum>(value, maximum);
                ordered &= previous <= value;
                reversed &= previous >= value;
                previous = value;
                Unsigned encoded = key(value);
                different |= encoded ^ first;
#if defined(__GNUC__) && !defined(__clang__)
                if constexpr (bytes == 4) {
                    ++counts[0][encoded & Unsigned{255}];
                    ++counts[1][(encoded >> 8) & Unsigned{255}];
                    ++counts[2][(encoded >> 16) & Unsigned{255}];
                    ++counts[3][(encoded >> 24) & Unsigned{255}];
                } else
#endif
                {
                    for (std::size_t byte = 0; byte < bytes; ++byte) {
                        ++counts[byte][encoded & Unsigned{255}];
                        if constexpr (bytes > 1) encoded >>= 8;
                    }
                }
            }
            return different;
        } else {
            const Unsigned first = key(values.front());
            Unsigned different = 0;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
            if (values.size() >= 128 && supports_avx2())
                different = scan_avx2<HasMaximum>(values, maximum, ordered, reversed);
            else
#endif
            {
                T previous = values.front();
                ordered = reversed = true;
                for (T value : values) {
                    check<HasMaximum>(value, maximum);
                    ordered &= previous <= value;
                    reversed &= previous >= value;
                    previous = value;
                    different |= key(value) ^ first;
                }
            }
            // 整列済みなら集計しない。散布する上位バイト数は差分から決める。
            if (ordered || reversed) return different;
            counts = {};
            if constexpr (bytes > 4) {
                const std::size_t active = (std::bit_width(different) + 7) / 8;
                if (active <= 4) {
                    for (T value : values) {
                        const Unsigned encoded = key(value);
                        ++counts[0][encoded & Unsigned{255}];
                        if (active > 1) ++counts[1][(encoded >> 8) & Unsigned{255}];
                        if (active > 2) ++counts[2][(encoded >> 16) & Unsigned{255}];
                        if (active > 3) ++counts[3][(encoded >> 24) & Unsigned{255}];
                    }
                    return different;
                }
            }
            for (T value : values) {
                Unsigned encoded = key(value);
                for (std::size_t byte = 0; byte < bytes; ++byte) {
                    ++counts[byte][encoded & Unsigned{255}];
                    if constexpr (bytes > 1) encoded >>= 8;
                }
            }
            return different;
        }
    }
    static void prefix(std::array<std::size_t, 256>& counts) noexcept {
        std::size_t offset = 0;
        for (auto& count : counts) {
            const auto current = count;
            count = offset;
            offset += current;
        }
    }
    template <bool HasMaximum>
    static void sort(std::vector<T>& values, std::vector<T>& buffer, T maximum) {
        const std::size_t n = values.size();
        if (n <= small_limit) {
            if (n) check<HasMaximum>(values[0], maximum);
            for (std::size_t i = 1; i < n; ++i) {
                const T value = values[i];
                check<HasMaximum>(value, maximum);
                std::size_t j = i;
                for (; j && value < values[j - 1]; --j) values[j] = values[j - 1];
                values[j] = value;
            }
            return;
        }
        Histogram counts;
        bool ordered, reversed;
        const Unsigned different = histogram<HasMaximum>(values, counts, maximum, ordered, reversed);
        if (ordered) return;
        if (reversed) {
            std::reverse(values.begin(), values.end());
            return;
        }
        buffer.resize(n);
        T* source = values.data();
        T* destination = buffer.data();
        for (std::size_t byte = 0; byte < bytes; ++byte) {
            const std::size_t shift = byte * 8;
            if (((different >> shift) & Unsigned{255}) == 0) continue;
            auto& offsets = counts[byte];
            prefix(offsets);
            for (std::size_t i = 0; i < n; ++i) {
                const T value = source[i];
                const auto bucket = static_cast<std::size_t>((key(value) >> shift) & Unsigned{255});
                destination[offsets[bucket]++] = value;
            }
            std::swap(source, destination);
        }
        if (source != values.data()) std::copy_n(source, n, values.data());
    }
};
} // namespace reinsirk::detail
#endif

#ifndef SIRKIT_RADIX_SORT_WORKSPACE_DEFINED
#define SIRKIT_RADIX_SORT_WORKSPACE_DEFINED
template </*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixInteger T> class RadixSortWorkspace {
    std::vector<T> buffer_;
public:
    void sort(std::vector<T>& values) {
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixSortDetail<T>::template sort<false>(values, buffer_, T{});
    }
    void sort(std::vector<T>& values, T maximum) {
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixSortDetail<T>::template sort<true>(values, buffer_, maximum);
    }
    void reserve(std::size_t count) { buffer_.reserve(count); }
    std::size_t capacity() const noexcept { return buffer_.capacity(); }
    void release() noexcept { std::vector<T>().swap(buffer_); }
};
#endif

#ifndef SIRKIT_RADIX_SORT_DEFINED
#define SIRKIT_RADIX_SORT_DEFINED
// 小配列は確保せず挿入ソート。整列済みは変更せず、一定のbyteは散布を省く。
template </*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixInteger T> void RadixSort(std::vector<T>& values) {
    RadixSortWorkspace<T> workspace;
    workspace.sort(values);
}
template </*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixInteger T> void RadixSort(std::vector<T>& values, T maximum) {
    RadixSortWorkspace<T> workspace;
    workspace.sort(values, maximum);
}
#endif

#ifndef SIRKIT_RADIX_SORT_ORDER_DEFINED
#define SIRKIT_RADIX_SORT_ORDER_DEFINED
template </*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixInteger T> std::vector<std::size_t> RadixSortOrder(const std::vector<T>& values) {
    using Detail = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixSortDetail<T>;
    using Unsigned = typename Detail::Unsigned;
    const std::size_t n = values.size();
    std::vector<std::size_t> order(n);
    std::iota(order.begin(), order.end(), std::size_t{0});
    if (n <= Detail::small_limit) {
        for (std::size_t i = 1; i < n; ++i) {
            const std::size_t index = order[i];
            std::size_t j = i;
            for (; j && values[index] < values[order[j - 1]]; --j) order[j] = order[j - 1];
            order[j] = index;
        }
        return order;
    }
    typename Detail::Histogram counts;
    bool ordered, reversed;
    const Unsigned different = Detail::template histogram<false>(values, counts, T{}, ordered, reversed);
    if (ordered) return order;
    if (reversed) {
        // 同じ値の区間内は元の添字順を保つ。
        std::size_t output = 0, end = n;
        while (end) {
            std::size_t begin = end - 1;
            while (begin && values[begin - 1] == values[end - 1]) --begin;
            for (std::size_t i = begin; i < end; ++i) order[output++] = i;
            end = begin;
        }
        return order;
    }
    std::vector<std::size_t> buffer(n);
    for (std::size_t byte = 0; byte < Detail::bytes; ++byte) {
        const std::size_t shift = byte * 8;
        if (((different >> shift) & Unsigned{255}) == 0) continue;
        auto& offsets = counts[byte];
        Detail::prefix(offsets);
        for (std::size_t index : order) {
            const auto bucket = static_cast<std::size_t>((Detail::key(values[index]) >> shift) & Unsigned{255});
            buffer[offsets[bucket]++] = index;
        }
        order.swap(buffer);
    }
    return order;
}
#endif

#ifndef SIRKIT_PERSISTENT_LI_CHAO_TREE_DEFINED
#define SIRKIT_PERSISTENT_LI_CHAO_TREE_DEFINED

template <std::signed_integral T = std::int64_t>
class PersistentLiChaoTree
{
    using Index = std::size_t;
    using Unsigned = std::make_unsigned_t<T>;

public:
    struct Line
    {
        T slope;
        T intercept;
    };

    class Version
    {
        friend class PersistentLiChaoTree;

    public:
        Version() = default;

    private:
        explicit Version(Index index)
            : index_(index)
        {
        }

        Index index_ = 0;
    };

    explicit PersistentLiChaoTree(std::vector<T> coordinates)
        : xs_(std::move(coordinates))
    {
        if (!std::ranges::is_sorted(xs_))
        {
            if constexpr (detail::RadixInteger<T>)
            {
                RadixSort(xs_);
            }
            else
            {
                std::ranges::sort(xs_);
            }
        }
        xs_.erase(std::unique(xs_.begin(), xs_.end()), xs_.end());
        if (xs_.size() >= 256)
        {
            // 座標を同じ幅の区間に分け、各区間に属する座標の添字を累積和で求める。
            const auto top = static_cast<Unsigned>(static_cast<Unsigned>(xs_.back()) - static_cast<Unsigned>(xs_.front()));
            const auto bits = std::min<Index>(15, std::bit_width(xs_.size() / 16));
            shift_ = std::bit_width(top) - std::min<Index>(std::bit_width(top), bits);
            blocks_.resize(Bucket(xs_.back()) + 2);
            for (const auto x : xs_)
            {
                ++blocks_[Bucket(x) + 1];
            }
            for (Index i = 1; i < blocks_.size(); ++i)
            {
                blocks_[i] += blocks_[i - 1];
            }
        }
    }

    // 書き込み済みの節点は不変。コピー先が追加する節点には新しい配列を使う。
    PersistentLiChaoTree(const PersistentLiChaoTree &other)
        : xs_(other.xs_), blocks_(other.blocks_), shift_(other.shift_), nodes_(other.nodes_), slots_(other.node_count()), entries_(other.entries_)
    {
    }
    PersistentLiChaoTree(PersistentLiChaoTree &&other) noexcept
        : xs_(std::move(other.xs_)), blocks_(std::move(other.blocks_)), shift_(other.shift_), nodes_(std::move(other.nodes_)), cursor_(std::exchange(other.cursor_, nullptr)),
          free_(std::exchange(other.free_, 0)), slots_(std::exchange(other.slots_, 0)),
          next_page_(std::exchange(other.next_page_, 16)), entries_(std::move(other.entries_))
    {
    }

    PersistentLiChaoTree &operator=(PersistentLiChaoTree other) noexcept
    {
        xs_.swap(other.xs_);
        blocks_.swap(other.blocks_);
        std::swap(shift_, other.shift_);
        nodes_.swap(other.nodes_);
        std::swap(cursor_, other.cursor_);
        std::swap(free_, other.free_);
        std::swap(slots_, other.slots_);
        std::swap(next_page_, other.next_page_);
        entries_.swap(other.entries_);
        return *this;
    }

    [[nodiscard]] Index node_count() const
    {
        return slots_ - free_;
    }

    [[nodiscard]] auto snapshot(Version version) const
    {
        CheckVersion(version);
        PersistentLiChaoTree copy(xs_);
        if (const Node *root = Root(version))
        {
            const Node *new_root = CopySubtree(root, copy);
            copy.entries_.back().root = new_root;
        }
        const Version result(copy.entries_.size());
        return std::pair{std::move(copy), result};
    }

    Version add_line(Version version, Line line)
    {
        CheckVersion(version);
        if (xs_.empty())
        {
            return {};
        }
        const auto *root = Root(version);
        if (root && root->line && !CanImprove(line, root->line, 0, xs_.size()))
        {
            return version;
        }
        return Update(version, 0, xs_.size(), line);
    }

    Version add_segment(Version version, T left, T right, Line line)
    {
        CheckVersion(version);
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right)
        {
            throw std::invalid_argument("PersistentLiChaoTree: reversed segment");
        }
#endif
        if (xs_.empty())
        {
            return {};
        }
        return Update(version, LowerBound(left), LowerBound(right), line);
    }

    std::optional<T> get(Version version, T x) const
    {
        CheckVersion(version);
        const Node *node = Root(version);
        if (!node)
        {
            return std::nullopt;
        }
#if defined(__GNUC__) || defined(__clang__)
        __builtin_prefetch(node);
#endif
        const Index position = LowerBound(x);
        if (position == xs_.size() || xs_[position] != x)
        {
            return std::nullopt;
        }
        Index from = 0;
        Index to = xs_.size();

        T best = std::numeric_limits<T>::max();
        bool found = false;
        while (node)
        {
            const auto &current = *node;
            if (current.line)
            {
                const T y = Evaluate(current.line, x);
                found = true;
                best = std::min(best, y);
            }
            const Index mid = from + (to - from) / 2;
            const bool left = position < mid;
            node = left ? current.left : current.right;
            from = left ? from : mid;
            to = left ? mid : to;
        }
        if (!found)
        {
            return std::nullopt;
        }
        return best;
    }

private:
    struct Node
    {
        Index line;
        const Node *left;
        const Node *right;
    };

    // 新しい版を作った直線と、その版の根を一緒に保存する。添字 0 は空の版。
    struct Entry
    {
        Line line;
        const Node *root;
    };
    static constexpr Node kEmpty{};
    std::vector<T> xs_;
    std::vector<Index> blocks_;
    unsigned shift_ = 0;
    std::vector<std::shared_ptr<Node[]>> nodes_;
    Node *cursor_ = nullptr;
    Index free_ = 0;
    Index slots_ = 0;
    Index next_page_ = 16;
    std::vector<Entry> entries_;

    // 最小値との差は符号なし整数で取る。両端に T の最小値と最大値があってもよい。
    [[nodiscard]] Index Bucket(T x) const
    {
        return static_cast<Unsigned>(static_cast<Unsigned>(x) - static_cast<Unsigned>(xs_.front())) >> shift_;
    }

    [[nodiscard]] const Node *Root(Version version) const
    {
        return version.index_ ? entries_[version.index_ - 1].root : nullptr;
    }

    [[nodiscard]] T Evaluate(Index line, T x) const
    {
        const auto &[slope, intercept] = entries_[line - 1].line;
        return static_cast<T>(slope * x + intercept);
    }

    // 2直線の差は単調なので、候補に有利な端だけを調べればよい。
    [[nodiscard]] bool CanImprove(Line candidate, Index current, Index first, Index last) const
    {
        const auto x = xs_[candidate.slope > entries_[current - 1].line.slope ? first : last - 1];
        return candidate.slope * x + candidate.intercept < Evaluate(current, x);
    }

    [[nodiscard]] Index LowerBound(T x) const
    {
        if (x <= xs_.front())
        {
            return 0;
        }
        if (xs_.back() < x)
        {
            return xs_.size();
        }
        const T *current = xs_.data();
        Index n = xs_.size();
        if (!blocks_.empty())
        {
            const auto bucket = Bucket(x);
            const auto lo = blocks_[bucket];
            const auto hi = blocks_[bucket + 1];
            if (lo == hi || x <= current[lo])
            {
                return lo;
            }
            current += lo;
            n = hi - lo;
        }
        // x 未満の最後の座標を探す。どちらに進んでも次に調べる区間の長さは同じ。
        for (; n > 1; n -= n / 2)
        {
            const auto half = n / 2;
            current += current[half] < x ? half : 0;
        }
        return static_cast<Index>(current - xs_.data()) + 1;
    }

    // 更新の途中では配列を確保しない。節点のアドレスは次の配列に移っても変わらない。
    void Reserve(Index required)
    {
        if (free_ < required)
        {
            // 次の確保までに半分以上を使えるよう、1回分の上限の2倍を下限にする。
            const Index amount = std::max(2 * required, next_page_);
            nodes_.push_back(std::make_shared_for_overwrite<Node[]>(amount));
            cursor_ = nodes_.back().get();
            slots_ = node_count() + amount;
            free_ = amount;
            next_page_ = std::min<Index>(8192, next_page_ * 2);
        }
    }

    const Node *Store(Node node)
    {
        *cursor_ = node;
        --free_;
        return cursor_++;
    }

    // 1つの版の節点は木をなす。その版から見える直線だけを新しい木に写す。
    const Node *CopySubtree(const Node *node, PersistentLiChaoTree &copy) const
    {
        if (!node)
        {
            return nullptr;
        }
        const Node *left = CopySubtree(node->left, copy);
        const Node *right = CopySubtree(node->right, copy);
        Index line = 0;
        if (node->line)
        {
            copy.entries_.push_back({entries_[node->line - 1].line, nullptr});
            line = copy.entries_.size();
        }
        copy.Reserve(1);
        return copy.Store({line, left, right});
    }

    const Node *InsertLine(const Node *id, Index candidate, Index from, Index to)
    {
        Node next = id ? *id : kEmpty;
        if (next.line == 0)
        {
            next.line = candidate;
            return Store(next);
        }
        const auto strictly_better = [&](Index at)
        {
            return Evaluate(candidate, xs_[at]) < Evaluate(next.line, xs_[at]);
        };
        const bool wins_left = strictly_better(from);
        const bool wins_right = strictly_better(to - 1);
        if (!wins_left && !wins_right)
        {
            return id;
        }
        if (wins_left && wins_right)
        {
            next.line = candidate;
            return Store(next);
        }
        const Index mid = from + (to - from) / 2;
        const bool wins_mid = strictly_better(mid);
        if (wins_mid)
        {
            std::swap(next.line, candidate);
        }
        const bool left = wins_left != wins_mid;
        const Node *&child = left ? next.left : next.right;
        const Node *before = child;
        child = left ? InsertLine(before, candidate, from, mid)
                     : InsertLine(before, candidate, mid, to);
        if (!wins_mid && child == before)
        {
            return id;
        }
        return Store(next);
    }

    const Node *InsertSegment(const Node *id, Index line, Index from, Index to, Index first, Index last)
    {
        if (first <= from && to <= last)
        {
            return InsertLine(id, line, from, to);
        }
        const Node old = id ? *id : kEmpty;
        if (old.line && !CanImprove(entries_[line - 1].line, old.line, std::max(from, first), std::min(to, last)))
        {
            return id;
        }
        Node next = old;
        const Index mid = from + (to - from) / 2;
        if (first < mid)
        {
            next.left = InsertSegment(old.left, line, from, mid, first, last);
        }
        if (last > mid)
        {
            next.right = InsertSegment(old.right, line, mid, to, first, last);
        }
        if (next.left == old.left && next.right == old.right)
        {
            return id;
        }
        return Store(next);
    }

    Version Update(Version version, Index first, Index last, Line line)
    {
        if (first == last)
        {
            return version;
        }
        // 区間の境界上と、分解した各区間への直線追加で複製する節点を数える。
        const Index depth = std::bit_width(xs_.size() - 1) + 1;
        const bool full = first == 0 && last == xs_.size();
        Reserve(full ? depth : 2 * depth * (depth + 1));
        const auto *before = Root(version);
        entries_.push_back({line, nullptr});
        const Node *root = full ? InsertLine(before, entries_.size(), 0, xs_.size())
                                : InsertSegment(before, entries_.size(), 0, xs_.size(), first, last);
        if (root == before)
        {
            entries_.pop_back();
            return version;
        }
        entries_.back().root = root;
        return Version(entries_.size());
    }

    void CheckVersion([[maybe_unused]] Version version) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (version.index_ > entries_.size())
        {
            throw std::out_of_range("PersistentLiChaoTree: invalid version");
        }
#endif
    }
};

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

// Verify support: Verify/current/common/persistent_li_chao_verify.hpp
// SPDX-License-Identifier: CC0-1.0
#include <cstdint>
#include <tuple>
#include <utility>
#include <vector>

template <bool Segments, class Tree = sirkit::PersistentLiChaoTree<std::int64_t>>
int VerifyPersistentLiChao()
{
    using T = std::int64_t;
    struct Operation
    {
        typename Tree::Line line{};
        T first{};
        T last{};
        bool query = false;
    };
    const auto read_line = [](Operation &op)
    {
        if constexpr (Segments)
        {
            verify_in >> op.first >> op.last;
        }
        verify_in >> op.line.slope >> op.line.intercept;
    };

    int n, q;
    verify_in >> n >> q;
    std::vector<Operation> operations(static_cast<std::size_t>(n) + q);
    for (int i = 0; i < n; ++i)
    {
        read_line(operations[i]);
    }
    std::vector<T> coordinates;
    coordinates.reserve(q);
    for (std::size_t i = n; i < operations.size(); ++i)
    {
        int type;
        verify_in >> type;
        auto &op = operations[i];
        if (type == 0)
        {
            read_line(op);
        }
        else
        {
            op.query = true;
            verify_in >> op.first;
            coordinates.push_back(op.first);
        }
    }

    Tree tree(std::move(coordinates));
    typename Tree::Version current;
    for (const auto &op : operations)
    {
        if (!op.query)
        {
            if constexpr (Segments)
            {
                current = tree.add_segment(current, op.first, op.last, op.line);
                // 照会は常に最新版に対して行う。履歴を分離できる木では、古い版を定期的に解放する。
                if constexpr (requires { tree.node_count(); tree.snapshot(current); })
                {
                    if (tree.node_count() >= (1u << 22))
                    {
                        std::tie(tree, current) = tree.snapshot(current);
                    }
                }
            }
            else
            {
                current = tree.add_line(current, op.line);
            }
        }
        else if (const auto result = tree.get(current, op.first))
        {
            verify_out << *result << '\n';
        }
        else
        {
            verify_out << "INFINITY\n";
        }
    }
    return 0;
}


int main()
{
    return VerifyPersistentLiChao<true>();
}
