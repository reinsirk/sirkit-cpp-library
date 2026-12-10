// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Sparse_Segment_Tree.cpp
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
