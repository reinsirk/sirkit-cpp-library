#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 5b50982fe7598386a7cd6576c9c0ad7ea260b0a993ea8bc1762acd5ab144804c
// Verify: https://judge.yosupo.jp/problem/point_set_range_composite_large_array
// Submission: https://judge.yosupo.jp/submission/422817

// Library: DataStructure/Sparse_Segment_Tree.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/sparse_segment_tree.md
//
// API一覧
// SparseSegmentTree<S,op,e>(n=0): 長さnの全要素を単位元で初期化。O(1)時間・領域。
// set(p,value): pを代入。等値比較できる型では単位元の代入で点を削除。償却O(1+log(n+1))。
// erase(p): pを単位元に戻し、点を削除したときtrue。O(1+log(n+1))。
// get(p): pの値。未登録位置は単位元。O(1+log(n+1))。
// prod(l,r): 0始まり半開区間[l,r)を左から右へ集約。空区間は単位元。O(1+log(n+1))。
// size()/all_prod()/stored_points(): 長さ・全体の集約・保存点数。各O(1)。
// 長さ・端点はuint64_t。領域は同時に保存した最大点数Pに対してO(P+1)。
// opとSのコピー・ムーブの構築・代入はnoexcept。演算の途中の値もSで表現できること。単位元の自動削除に使う比較は設定前に行う。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SPARSE_SEGMENT_TREE_DEFINED
#define SIRKIT_SPARSE_SEGMENT_TREE_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline std::size_t NextSparseSegmentTreeCapacity(std::size_t used, std::size_t capacity, std::size_t extra,
                                                 std::size_t limit)
{
    if (extra > limit - used)
    {
        throw std::length_error("SparseSegmentTree: too many nodes");
    }
    if (used + extra <= capacity)
    {
        return capacity;
    }
    return std::max(used + extra, capacity + std::min(capacity, limit - capacity));
}
}

template <class S, auto op, auto e>
class SparseSegmentTree
{
    static_assert(std::is_nothrow_invocable_r_v<S, decltype(op), const S &, const S &>);
    static_assert(std::is_nothrow_copy_constructible_v<S> && std::is_nothrow_move_constructible_v<S> &&
                  std::is_nothrow_copy_assignable_v<S> && std::is_nothrow_move_assignable_v<S>);

public:
    explicit SparseSegmentTree(std::uint64_t n = 0) : length_(n), identity_(std::invoke(e))
    {
    }

    SparseSegmentTree(const SparseSegmentTree &) = default;

    SparseSegmentTree(SparseSegmentTree &&other) noexcept
        : nodes_(std::move(other.nodes_)), length_(std::exchange(other.length_, 0)), identity_(other.identity_),
          root_(std::exchange(other.root_, 0)), free_(std::exchange(other.free_, 0)),
          points_(std::exchange(other.points_, 0)), free_count_(std::exchange(other.free_count_, 0)),
          bucket_roots_(std::move(other.bucket_roots_)), bucket_products_(std::move(other.bucket_products_)),
          bucket_shift_(std::exchange(other.bucket_shift_, 0)), next_probe_(std::exchange(other.next_probe_, kFirstProbe))
    {
        other.nodes_.clear();
        other.bucket_roots_.clear();
        other.bucket_products_.clear();
    }

    SparseSegmentTree &operator=(SparseSegmentTree other) noexcept
    {
        nodes_.swap(other.nodes_);
        std::swap(length_, other.length_);
        std::swap(identity_, other.identity_);
        std::swap(root_, other.root_);
        std::swap(free_, other.free_);
        std::swap(points_, other.points_);
        std::swap(free_count_, other.free_count_);
        bucket_roots_.swap(other.bucket_roots_);
        bucket_products_.swap(other.bucket_products_);
        std::swap(bucket_shift_, other.bucket_shift_);
        std::swap(next_probe_, other.next_probe_);
        return *this;
    }

    [[nodiscard]] std::uint64_t size() const noexcept
    {
        return length_;
    }

    [[nodiscard]] std::size_t stored_points() const noexcept
    {
        return points_;
    }

    [[nodiscard]] S all_prod() const noexcept
    {
        return bucket_products_.empty() ? Aggregate(root_) : bucket_products_[1];
    }

    void set(std::uint64_t position, S value)
    {
        CheckPosition(position);
        if constexpr (std::equality_comparable<S>)
        {
            if (std::as_const(value) == std::as_const(identity_))
            {
                EraseAt(position);
                return;
            }
        }
        if (bucket_roots_.empty())
        {
            MaybeBuildBuckets();
        }
        auto &root = RootFor(position);
        root = Set(root, position, value);
        if (!bucket_roots_.empty())
        {
            RefreshBucket(position, root);
        }
    }

    bool erase(std::uint64_t position)
    {
        CheckPosition(position);
        return EraseAt(position);
    }

    [[nodiscard]] S get(std::uint64_t position) const
    {
        CheckPosition(position);
        auto node = bucket_roots_.empty() ? root_ : bucket_roots_[position >> bucket_shift_];
        while (node != 0)
        {
            const auto &current = At(node);
            if (current.left == 0)
            {
                return current.pivot == position ? current.aggregate : identity_;
            }
            node = position < current.pivot ? current.left : current.right;
        }
        return identity_;
    }

    [[nodiscard]] S prod(std::uint64_t left, std::uint64_t right) const
    {
        CheckRange(left, right);
        if (left == right || points_ == 0)
        {
            return identity_;
        }
        if (left == 0 && right == length_)
        {
            return all_prod();
        }
        if (bucket_roots_.empty())
        {
            return Fold(root_, left, right);
        }
        const auto first = static_cast<Index>(left >> bucket_shift_);
        const auto last = static_cast<Index>((right - 1) >> bucket_shift_);
        if (first == last)
        {
            const auto root = bucket_roots_[first];
            return root == 0 ? identity_ : Fold(root, left, right);
        }
        const auto first_root = bucket_roots_[first];
        const auto last_root = bucket_roots_[last];
        auto prefix = first_root == 0 ? identity_ : Suffix(first_root, left);
        auto suffix = last_root == 0 ? identity_ : Prefix(last_root, right);
        auto begin = first + 1 + kBucketCount;
        auto end = last + kBucketCount;
        while (begin < end)
        {
            if (begin & 1U)
            {
                prefix = Product(prefix, bucket_products_[begin++]);
            }
            if (end & 1U)
            {
                suffix = Product(bucket_products_[--end], suffix);
            }
            begin >>= 1;
            end >>= 1;
        }
        return Product(prefix, suffix);
    }

private:
    using Index = std::uint32_t;
    static constexpr unsigned int kBucketBits = sizeof(S) <= 8 ? 16 : 12;
    static constexpr Index kBucketCount = Index{1} << kBucketBits;
    static constexpr std::size_t kFirstProbe = kBucketCount / 4;

    struct Node
    {
        // 葉のpivotは位置。分岐では右半分の先頭で、最下位の1ビットが半幅を表す。
        std::uint64_t pivot = 0;
        Index left = 0, right = 0;
        S aggregate;
    };

    std::vector<Node> nodes_;
    std::uint64_t length_;
    S identity_;
    Index root_ = 0, free_ = 0;
    std::size_t points_ = 0, free_count_ = 0;
    std::vector<Index> bucket_roots_;
    std::vector<S> bucket_products_;
    unsigned int bucket_shift_ = 0;
    std::uint64_t next_probe_ = kFirstProbe;

    static std::uint64_t Half(const Node &node) noexcept
    {
        return node.pivot & (std::uint64_t{0} - node.pivot);
    }

    Index &RootFor(std::uint64_t position) noexcept
    {
        return bucket_roots_.empty() ? root_ : bucket_roots_[position >> bucket_shift_];
    }

    [[nodiscard]] S Aggregate(Index root) const noexcept
    {
        return root == 0 ? identity_ : At(root).aggregate;
    }

    void CollectBuckets(Index index, unsigned int shift, std::vector<Index> &roots) const
    {
        const auto &node = At(index);
        if (node.left == 0 || Half(node) < (std::uint64_t{1} << shift))
        {
            roots[node.pivot >> shift] = index;
            return;
        }
        CollectBuckets(node.left, shift, roots);
        CollectBuckets(node.right, shift, roots);
    }

    void ReleaseUpperBranches(Index index, unsigned int shift) noexcept
    {
        const auto &node = At(index);
        if (node.left != 0 && Half(node) >= (std::uint64_t{1} << shift))
        {
            ReleaseUpperBranches(node.left, shift);
            ReleaseUpperBranches(node.right, shift);
            Release(index);
        }
    }

    void MaybeBuildBuckets()
    {
        if (points_ != next_probe_ || length_ <= 4 * kBucketCount)
        {
            return;
        }
        // 探索は保存点数が倍増したときだけ行い、値の上書きでは繰り返さない。
        next_probe_ *= 2;
        const auto shift = std::bit_width(length_ - 1) - kBucketBits;
        std::vector<Index> roots(kBucketCount);
        CollectBuckets(root_, shift, roots);
        if (std::ranges::count_if(roots, [](Index root) { return root != 0; }) < kBucketCount / 8)
        {
            return;
        }
        std::vector<S> products(2 * kBucketCount, identity_);
        for (Index i = 0; i < kBucketCount; ++i)
        {
            products[i + kBucketCount] = Aggregate(roots[i]);
        }
        for (auto i = kBucketCount; i > 1;)
        {
            --i;
            products[i] = Product(products[2 * i], products[2 * i + 1]);
        }
        // 確保が済んだら上位の分岐だけを解放し、下位の木を再利用する。
        ReleaseUpperBranches(root_, shift);
        root_ = 0;
        bucket_shift_ = shift;
        bucket_roots_.swap(roots);
        bucket_products_.swap(products);
    }

    void RefreshBucket(std::uint64_t position, Index root) noexcept
    {
        auto i = static_cast<Index>(position >> bucket_shift_) + kBucketCount;
        bucket_products_[i] = Aggregate(root);
        while (i > 1)
        {
            i >>= 1;
            bucket_products_[i] = Product(bucket_products_[2 * i], bucket_products_[2 * i + 1]);
        }
    }

    bool EraseAt(std::uint64_t position) noexcept
    {
        const auto old_points = points_;
        auto &root = RootFor(position);
        root = Erase(root, position);
        const bool removed = points_ != old_points;
        if (removed && !bucket_roots_.empty())
        {
            if (points_ != 0)
            {
                RefreshBucket(position, root);
            }
            else
            {
                // 空になった後は、点が分散したときにだけ上位ビットの表を作り直す。
                bucket_roots_.clear();
                bucket_products_.clear();
                bucket_shift_ = 0;
                next_probe_ = kFirstProbe;
            }
        }
        return removed;
    }

    void CheckPosition([[maybe_unused]] std::uint64_t position) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (position >= length_)
        {
            throw std::out_of_range("SparseSegmentTree: invalid position");
        }
#endif
    }

    void CheckRange([[maybe_unused]] std::uint64_t left, [[maybe_unused]] std::uint64_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > length_)
        {
            throw std::out_of_range("SparseSegmentTree: invalid range");
        }
#endif
    }

    void Reserve(std::size_t extra)
    {
        const auto slots = extra - std::min(extra, free_count_);
        const auto limit = std::min<std::size_t>(std::numeric_limits<Index>::max(), nodes_.max_size());
        nodes_.reserve(/*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::NextSparseSegmentTreeCapacity(
            nodes_.size(), nodes_.capacity(), slots, limit));
    }

    [[nodiscard]] const Node &At(Index index) const noexcept
    {
        return nodes_[index - 1];
    }

    Node &At(Index index) noexcept
    {
        return nodes_[index - 1];
    }

    Index Allocate(Node node) noexcept
    {
        if (free_ == 0)
        {
            nodes_.push_back(std::move(node));
            return static_cast<Index>(nodes_.size());
        }
        const auto index = free_;
        free_ = At(index).left;
        --free_count_;
        At(index) = std::move(node);
        return index;
    }

    void Release(Index index) noexcept
    {
        auto &node = At(index);
        node.aggregate = identity_;
        node.left = free_;
        free_ = index;
        ++free_count_;
    }

    static S Product(const S &left, const S &right) noexcept
    {
        return std::invoke(op, left, right);
    }

    void Pull(Index index) noexcept
    {
        auto &node = At(index);
        node.aggregate = Product(At(node.left).aggregate, At(node.right).aggregate);
    }

    Index Set(Index index, std::uint64_t position, const S &value)
    {
        if (index == 0)
        {
            Reserve(1);
            ++points_;
            return Allocate({position, 0, 0, value});
        }
        std::array<Index, std::numeric_limits<std::uint64_t>::digits> path;
        std::size_t depth = 0;
        for (;;)
        {
            auto &node = At(index);
            const auto pivot = node.pivot;
            const auto difference = pivot ^ position;
            if (node.left == 0 ? difference != 0 : (difference >> 1) >= Half(node))
            {
                const auto half = std::bit_floor(difference);
                const auto split = (position | half) & ~(half - 1);
                Reserve(2);
                ++points_;
                const auto leaf = Allocate({position, 0, 0, value});
                const auto left = position < split ? leaf : index;
                const auto right = position < split ? index : leaf;
                index = Allocate({split, left, right, Product(At(left).aggregate, At(right).aggregate)});
                break;
            }
            if (node.left == 0)
            {
                node.aggregate = value;
                break;
            }
            path[depth++] = index;
            index = position < pivot ? node.left : node.right;
        }
        // 挿入で節点の格納先が移動し得るため、添字を使って上へ戻る。
        while (depth != 0)
        {
            const auto parent = path[--depth];
            auto &node = At(parent);
            (position < node.pivot ? node.left : node.right) = index;
            Pull(parent);
            index = parent;
        }
        return index;
    }

    Index Erase(Index index, std::uint64_t position) noexcept
    {
        if (index == 0)
        {
            return 0;
        }
        auto &node = At(index);
        if (node.left == 0)
        {
            if (node.pivot != position)
            {
                return index;
            }
            Release(index);
            --points_;
            return 0;
        }
        auto &child = position < node.pivot ? node.left : node.right;
        child = Erase(child, position);
        if (child == 0)
        {
            const auto sibling = node.left == 0 ? node.right : node.left;
            Release(index);
            return sibling;
        }
        Pull(index);
        return index;
    }

    [[nodiscard]] S Prefix(Index index, std::uint64_t right) const noexcept
    {
        S accumulated = identity_;
        for (;;)
        {
            const auto &node = At(index);
            if (node.left == 0)
            {
                return node.pivot < right ? Product(accumulated, node.aggregate) : accumulated;
            }
            const auto half = Half(node);
            if (right <= node.pivot - half)
            {
                return accumulated;
            }
            if ((node.pivot | (half - 1)) < right)
            {
                return Product(accumulated, node.aggregate);
            }
            if (right <= node.pivot)
            {
                index = node.left;
            }
            else
            {
                accumulated = Product(accumulated, At(node.left).aggregate);
                index = node.right;
            }
        }
    }

    [[nodiscard]] S Suffix(Index index, std::uint64_t left) const noexcept
    {
        S accumulated = identity_;
        for (;;)
        {
            const auto &node = At(index);
            if (node.left == 0)
            {
                return node.pivot >= left ? Product(node.aggregate, accumulated) : accumulated;
            }
            const auto half = Half(node);
            if ((node.pivot | (half - 1)) < left)
            {
                return accumulated;
            }
            if (left <= node.pivot - half)
            {
                return Product(node.aggregate, accumulated);
            }
            if (node.pivot <= left)
            {
                index = node.right;
            }
            else
            {
                accumulated = Product(At(node.right).aggregate, accumulated);
                index = node.left;
            }
        }
    }

    [[nodiscard]] S Fold(Index index, std::uint64_t left, std::uint64_t right) const noexcept
    {
        for (;;)
        {
            const auto &node = At(index);
            if (node.left == 0)
            {
                return left <= node.pivot && node.pivot < right ? node.aggregate : identity_;
            }
            // 上端を閉区間で持つと、最上位ビットで分岐した場合もあふれない。
            const auto half = Half(node);
            const auto first = node.pivot - half;
            const auto last = node.pivot | (half - 1);
            if (right <= first || last < left)
            {
                return identity_;
            }
            if (left <= first && last < right)
            {
                return node.aggregate;
            }
            if (right <= node.pivot)
            {
                index = node.left;
            }
            else if (node.pivot <= left)
            {
                index = node.right;
            }
            else
            {
                return Product(Suffix(node.left, left), Prefix(node.right, right));
            }
        }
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

// Verify support: Verify/current/common/unsigned_block_input.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

#ifndef SIRKIT_VERIFY_UNSIGNED_BLOCK_INPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_BLOCK_INPUT_DEFINED

// Reads whitespace-delimited unsigned 32-bit decimal fields, up to ten digits each.
class VerifyUnsignedBlockInput
{
    static constexpr std::size_t block = 128 * 1024;
    static constexpr std::size_t lookahead = 10;
    std::FILE *file_;
    std::array<unsigned char, block + lookahead> buffer_;
    std::size_t position_ = 0;
    std::size_t end_ = 0;
    bool eof_ = false;

    void refill()
    {
        const auto remaining = end_ - position_;
        std::memmove(buffer_.data(), buffer_.data() + position_, remaining);
        const auto read = std::fread(buffer_.data() + remaining, 1, block - remaining, file_);
        position_ = 0;
        end_ = remaining + read;
        eof_ = read < block - remaining;
        std::fill_n(buffer_.data() + end_, lookahead, 0);
    }

    static std::uint32_t parse(const unsigned char *&cursor)
    {
        std::uint32_t value = 0;
        if constexpr (std::endian::native == std::endian::little)
        {
            std::uint64_t word;
            std::memcpy(&word, cursor, sizeof(word));
            constexpr std::uint64_t zero = 0x3030303030303030ULL;
            constexpr std::uint64_t bias = 0x4646464646464646ULL;
            constexpr std::uint64_t high = 0x8080808080808080ULL;
            // 連続する8桁を、2桁・4桁のまとまりに順に変換する。
            if ((((word - zero) | (word + bias)) & high) == 0)
            {
                const auto digits = word & 0x0f0f0f0f0f0f0f0fULL;
                const auto pairs = (digits * 10 + (digits >> 8)) & 0x00ff00ff00ff00ffULL;
                const auto quads = (pairs * 100 + (pairs >> 16)) & 0x0000ffff0000ffffULL;
                value = static_cast<std::uint32_t>(quads) * 10000 + static_cast<std::uint32_t>(quads >> 32);
                cursor += 8;
            }
        }
        while (static_cast<unsigned>(*cursor - '0') < 10)
        {
            value = value * 10 + (*cursor - '0');
            ++cursor;
        }
        return value;
    }

public:
    explicit VerifyUnsignedBlockInput(std::FILE *file = stdin) : file_(file) {}

    bool read(std::span<std::uint32_t> values)
    {
        auto *out = values.data();
        std::size_t written = 0;
        while (written < values.size())
        {
            if (!eof_ && end_ - position_ < lookahead)
            {
                refill();
            }
            const auto *cursor = buffer_.data() + position_;
            const auto *end = buffer_.data() + (eof_ ? end_ : end_ - lookahead + 1);
            while (cursor < end && written < values.size())
            {
                if (*cursor <= ' ')
                {
                    ++cursor;
                    continue;
                }
                const auto *start = cursor;
                out[written] = parse(cursor);
                if (cursor == start)
                {
                    return false;
                }
                ++written;
                if (cursor < buffer_.data() + end_)
                {
                    ++cursor;
                }
            }
            position_ = static_cast<std::size_t>(cursor - buffer_.data());
            if (eof_ && position_ == end_)
            {
                break;
            }
        }
        return written == values.size();
    }
};
#endif


#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace
{
constexpr std::uint32_t kMod = 998244353;

struct Affine
{
    std::uint32_t a, b;

    constexpr bool operator==(const Affine &) const noexcept = default;
};

constexpr Affine Compose(Affine left, Affine right) noexcept
{
    return {
        static_cast<std::uint32_t>(std::uint64_t{right.a} * left.a % kMod),
        static_cast<std::uint32_t>((std::uint64_t{right.a} * left.b + right.b) % kMod),
    };
}

constexpr Affine Identity() noexcept
{
    return {1, 0};
}

using Tree = SparseSegmentTree<Affine, Compose, Identity>;

template <bool Trimmed>
void ApplyOperations(Tree &data, std::span<const std::uint32_t> operations, std::uint32_t first,
                     std::uint32_t last)
{
    for (std::size_t i = 0; i < operations.size(); i += 4)
    {
        if (operations[i] == 0)
        {
            data.set(operations[i + 1] - first, {operations[i + 2], operations[i + 3]});
        }
        else
        {
            auto left = operations[i + 1], right = operations[i + 2];
            if constexpr (Trimmed)
            {
                left = std::clamp(left, first, last) - first;
                right = std::clamp(right, first, last) - first;
            }
            const auto fold = data.prod(left, right);
            verify_out << (std::uint64_t{fold.a} * operations[i + 3] + fold.b) % kMod << '\n';
        }
    }
}

std::pair<std::uint32_t, std::uint32_t> UpdateExtent(std::span<const std::uint32_t> operations,
                                                    std::uint32_t n)
{
    auto first = n;
    std::uint32_t last = 0;
    for (std::size_t i = 0; i < operations.size(); i += 4)
    {
        if (operations[i] == 0)
        {
            first = std::min(first, operations[i + 1]);
            last = std::max(last, operations[i + 1] + 1);
        }
    }
    return {std::min(first, last), last};
}
}

int main()
{
    VerifyUnsignedBlockInput input;
    std::array<std::uint32_t, 2> dimensions{};
    if (!input.read(dimensions))
    {
        return 0;
    }
    const auto [n, q] = dimensions;
    constexpr std::size_t kBatch = 1024;
    std::array<std::uint32_t, 4 * kBatch> buffer;
    const auto initial_count = std::min<std::size_t>(q, kBatch);
    const auto initial = std::span(buffer).first(4 * initial_count);
    if (!input.read(initial))
    {
        return 0;
    }
    const auto [initial_first, initial_last] = UpdateExtent(initial, n);
    if (n <= kBatch || q <= 4 * kBatch || initial_last - initial_first <= kBatch)
    {
        Tree data(n);
        ApplyOperations<false>(data, initial, 0, n);
        for (std::size_t remaining = q - initial_count; remaining != 0;)
        {
            const auto count = std::min(remaining, kBatch);
            const auto block = std::span(buffer).first(4 * count);
            if (!input.read(block))
            {
                return 0;
            }
            ApplyOperations<false>(data, block, 0, n);
            remaining -= count;
        }
        return 0;
    }
    std::vector<std::uint32_t> operations(4 * static_cast<std::size_t>(q));
    std::copy(initial.begin(), initial.end(), operations.begin());
    if (!input.read(std::span(operations).subspan(initial.size())))
    {
        return 0;
    }
    // 代入位置の外側は単位元のままなので、座標の間隔を保ったまま切り落とせる。
    const auto [first, last] = UpdateExtent(operations, n);
    Tree data(last - first);
    ApplyOperations<true>(data, operations, first, last);
}
