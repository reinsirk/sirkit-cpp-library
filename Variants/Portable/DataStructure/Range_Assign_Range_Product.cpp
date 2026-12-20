// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Range_Assign_Range_Product.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_assign_range_product.md
//
// API一覧
// RangeAssignRangeProduct<S,op,e>(n=0): 長さnを単位元で初期化。O(1)。
// RangeAssignRangeProduct(n,initial): 一様な初期値でO(1+log(n+1))時間・O(1)領域。
// RangeAssignRangeProduct(values): 初期列からO(n+1)時間・領域。
// assign(l,r,value): 0始まり半開区間[l,r)に同じ値を代入。償却O(1+log(n+1))。
// prod(l,r): 現在の区間積を左から右へ計算。空区間は単位元。O(1+log(n+1))。
// get(p): 位置pの値。O(1+log(n+1))。
// all_prod()/size()/stored_ranges(): 全体の積・長さ・保存区間数。各O(1)。
// 領域は、同時に保存した最大区間数Pに対してO(P+1)。添字・長さはuint64_t。
// 値の等値比較は不要。opとSのコピー・ムーブの構築・代入はnoexcept。演算の途中の値もSで表現できること。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_ASSIGN_RANGE_PRODUCT_DEFINED
#define SIRKIT_RANGE_ASSIGN_RANGE_PRODUCT_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline std::size_t NextRangeAssignProductCapacity(std::size_t used, std::size_t capacity,
                                                  std::size_t extra, std::size_t limit)
{
    if (extra > limit - used)
    {
        throw std::length_error("RangeAssignRangeProduct: too many ranges");
    }
    if (used + extra <= capacity)
    {
        return capacity;
    }
    return std::max(used + extra, capacity + std::min(capacity, limit - capacity));
}
}

template <class S, auto op, auto e>
class RangeAssignRangeProduct
{
    static_assert(std::is_nothrow_invocable_r_v<S, decltype(op), const S &, const S &>);
    static_assert(std::is_nothrow_copy_constructible_v<S> && std::is_nothrow_move_constructible_v<S> &&
                  std::is_nothrow_copy_assignable_v<S> && std::is_nothrow_move_assignable_v<S>);

public:
    explicit RangeAssignRangeProduct(std::uint64_t n = 0)
        : length_(n), identity_(std::invoke(e))
    {
        BuildUniform(identity_, identity_);
    }

    RangeAssignRangeProduct(std::uint64_t n, const S &initial)
        : length_(n), identity_(std::invoke(e))
    {
        BuildUniform(initial, Power(initial, n));
    }

    explicit RangeAssignRangeProduct(std::span<const S> values)
        : length_(values.size()), identity_(std::invoke(e))
    {
        Reserve(values.size());
        root_ = Build(values, 0);
    }

    RangeAssignRangeProduct(const RangeAssignRangeProduct &) = default;

    RangeAssignRangeProduct(RangeAssignRangeProduct &&other) noexcept
        : nodes_(std::move(other.nodes_)), length_(std::exchange(other.length_, 0)), identity_(other.identity_),
          root_(std::exchange(other.root_, 0)), free_(std::exchange(other.free_, 0)),
          free_count_(std::exchange(other.free_count_, 0))
    {
        other.nodes_.clear();
    }

    RangeAssignRangeProduct &operator=(RangeAssignRangeProduct other) noexcept
    {
        nodes_.swap(other.nodes_);
        std::swap(length_, other.length_);
        std::swap(identity_, other.identity_);
        std::swap(root_, other.root_);
        std::swap(free_, other.free_);
        std::swap(free_count_, other.free_count_);
        return *this;
    }

    [[nodiscard]] std::uint64_t size() const noexcept
    {
        return length_;
    }

    [[nodiscard]] std::size_t stored_ranges() const noexcept
    {
        return nodes_.size() - free_count_;
    }

    [[nodiscard]] S all_prod() const noexcept
    {
        return Aggregate(root_);
    }

    void assign(std::uint64_t left, std::uint64_t right, const S &value)
    {
        CheckRange(left, right);
        if (left == right)
        {
            return;
        }
        const auto length = right - left;
        const S copy = value;
        const S aggregate = length == 1 ? copy : Power(copy, length);
        if (length == length_)
        {
            // 根を再利用し、毎回全区間を代入する場合に確保しない。
            ReleaseSubtree(At(root_).left);
            ReleaseSubtree(At(root_).right);
            At(root_) = MakeRun(0, length, copy, aggregate);
            return;
        }

        // 1区間の途中を両側に残す場合だけ2節点増える。非空の区間数は長さを超えない。
        Reserve(static_cast<std::size_t>(std::min<std::uint64_t>(2, length_ - stored_ranges())));
        root_ = Replace(root_, left, right, 0, length_, copy, aggregate);
    }

    [[nodiscard]] S get(std::uint64_t position) const
    {
        CheckPosition(position);
        auto index = root_;
        for (;;)
        {
            const auto &node = At(index);
            if (position < node.begin)
            {
                index = node.left;
            }
            else if (position < node.end)
            {
                return node.value;
            }
            else
            {
                index = node.right;
            }
        }
    }

    [[nodiscard]] S prod(std::uint64_t left, std::uint64_t right) const
    {
        CheckRange(left, right);
        return left == right ? identity_ : Fold(root_, left, right, 0, length_);
    }

private:
    using Index = std::uint32_t;

    struct Node
    {
        std::uint64_t begin, end;
        Index left, right;
        unsigned height;
        S value, run_product, aggregate;
    };

    std::vector<Node> nodes_;
    std::uint64_t length_;
    S identity_;
    Index root_ = 0, free_ = 0;
    std::size_t free_count_ = 0;

    void CheckPosition([[maybe_unused]] std::uint64_t position) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (position >= length_)
        {
            throw std::out_of_range("RangeAssignRangeProduct: invalid position");
        }
#endif
    }

    void CheckRange([[maybe_unused]] std::uint64_t left, [[maybe_unused]] std::uint64_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > length_)
        {
            throw std::out_of_range("RangeAssignRangeProduct: invalid range");
        }
#endif
    }

    void Reserve(std::size_t extra)
    {
        const auto slots = extra - std::min(extra, free_count_);
        const auto slot_limit = std::min<std::size_t>(std::numeric_limits<Index>::max(), nodes_.max_size());
        const auto limit = static_cast<std::size_t>(std::min<std::uint64_t>(length_, slot_limit));
        nodes_.reserve(/*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::NextRangeAssignProductCapacity(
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

    [[nodiscard]] unsigned Height(Index index) const noexcept
    {
        return index == 0 ? 0 : At(index).height;
    }

    [[nodiscard]] const S &Aggregate(Index index) const noexcept
    {
        return index == 0 ? identity_ : At(index).aggregate;
    }

    static S Product(const S &left, const S &right) noexcept
    {
        return std::invoke(op, left, right);
    }

    S Power(const S &value, std::uint64_t length) const noexcept
    {
        if (length == 0)
        {
            return identity_;
        }
        // 下位から二乗を進め、最初の立ったビットで積を初期化する。
        auto factor = value;
        for (; (length & 1) == 0; length >>= 1)
        {
            factor = Product(factor, factor);
        }
        auto result = factor;
        while ((length >>= 1) != 0)
        {
            factor = Product(factor, factor);
            if ((length & 1) != 0)
            {
                result = Product(result, factor);
            }
        }
        return result;
    }

    static Node MakeRun(std::uint64_t begin, std::uint64_t end, const S &value, const S &aggregate) noexcept
    {
        return {begin, end, 0, 0, 1, value, aggregate, aggregate};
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

    void ReleaseSubtree(Index index) noexcept
    {
        if (index == 0)
        {
            return;
        }
        auto &node = At(index);
        ReleaseSubtree(node.left);
        ReleaseSubtree(node.right);
        Release(index);
    }

    void BuildUniform(const S &value, const S &aggregate)
    {
        if (length_ != 0)
        {
            Reserve(1);
            root_ = Allocate(MakeRun(0, length_, value, aggregate));
        }
    }

    Index Build(std::span<const S> values, std::uint64_t begin) noexcept
    {
        if (values.empty())
        {
            return 0;
        }
        const auto middle = values.size() / 2;
        const auto position = begin + middle;
        const auto index = Allocate(MakeRun(position, position + 1, values[middle], values[middle]));
        At(index).left = Build(values.first(middle), begin);
        At(index).right = Build(values.subspan(middle + 1), position + 1);
        Pull(index);
        return index;
    }

    void Pull(Index index) noexcept
    {
        auto &node = At(index);
        node.height = std::max(Height(node.left), Height(node.right)) + 1;
        auto aggregate = node.run_product;
        if (node.left != 0)
        {
            aggregate = Product(At(node.left).aggregate, aggregate);
        }
        if (node.right != 0)
        {
            aggregate = Product(aggregate, At(node.right).aggregate);
        }
        node.aggregate = aggregate;
    }

    Index RotateLeft(Index index) noexcept
    {
        auto &node = At(index);
        const auto pivot = node.right;
        node.right = At(pivot).left;
        At(pivot).left = index;
        Pull(index);
        Pull(pivot);
        return pivot;
    }

    Index RotateRight(Index index) noexcept
    {
        auto &node = At(index);
        const auto pivot = node.left;
        node.left = At(pivot).right;
        At(pivot).right = index;
        Pull(index);
        Pull(pivot);
        return pivot;
    }

    Index Balance(Index index) noexcept
    {
        auto &node = At(index);
        if (Height(node.left) > Height(node.right) + 1)
        {
            const auto &left = At(node.left);
            if (Height(left.left) < Height(left.right))
            {
                node.left = RotateLeft(node.left);
            }
            return RotateRight(index);
        }
        if (Height(node.right) > Height(node.left) + 1)
        {
            const auto &right = At(node.right);
            if (Height(right.right) < Height(right.left))
            {
                node.right = RotateRight(node.right);
            }
            return RotateLeft(index);
        }
        Pull(index);
        return index;
    }

    // left、middle、rightは互いに素で、middleは1区間の根として使う。
    Index Join(Index left, Index middle, Index right) noexcept
    {
        if (Height(left) > Height(right) + 1)
        {
            At(left).right = Join(At(left).right, middle, right);
            return Balance(left);
        }
        if (Height(right) > Height(left) + 1)
        {
            At(right).left = Join(left, middle, At(right).left);
            return Balance(right);
        }
        auto &node = At(middle);
        node.left = left;
        node.right = right;
        Pull(middle);
        return middle;
    }

    void Release(Index index) noexcept
    {
        auto &node = At(index);
        if constexpr (!std::is_trivially_copyable_v<S>)
        {
            node.value = node.run_product = node.aggregate = identity_;
        }
        node.left = free_;
        free_ = index;
        ++free_count_;
    }

    // 境界をたどり、捨てる側を組み直さずに解放する。
    Index KeepPrefix(Index index, std::uint64_t cutoff, std::uint64_t begin) noexcept
    {
        if (cutoff == begin)
        {
            ReleaseSubtree(index);
            return 0;
        }
        auto &node = At(index);
        const auto left = node.left, right = node.right;
        if (cutoff <= node.begin)
        {
            const auto head = KeepPrefix(left, cutoff, begin);
            ReleaseSubtree(right);
            Release(index);
            return head;
        }
        if (cutoff < node.end)
        {
            ReleaseSubtree(right);
            node.end = cutoff;
            node.run_product = Power(node.value, node.end - node.begin);
            return Join(left, index, 0);
        }
        return Join(left, index, KeepPrefix(right, cutoff, node.end));
    }

    Index KeepSuffix(Index index, std::uint64_t cutoff, std::uint64_t end) noexcept
    {
        if (cutoff == end)
        {
            ReleaseSubtree(index);
            return 0;
        }
        auto &node = At(index);
        const auto left = node.left, right = node.right;
        if (cutoff >= node.end)
        {
            const auto tail = KeepSuffix(right, cutoff, end);
            ReleaseSubtree(left);
            Release(index);
            return tail;
        }
        if (cutoff > node.begin)
        {
            ReleaseSubtree(left);
            node.begin = cutoff;
            node.run_product = Power(node.value, node.end - node.begin);
            return Join(0, index, right);
        }
        return Join(KeepSuffix(left, cutoff, node.begin), index, right);
    }

    // 両端が別れるまでは同じ子へ進み、戻りながら影響を受けた枝を結び直す。
    Index Replace(Index index, std::uint64_t first, std::uint64_t last, std::uint64_t begin, std::uint64_t end,
                  const S &value, const S &aggregate) noexcept
    {
        auto &node = At(index);
        const auto left = node.left, right = node.right;
        if (last <= node.begin)
        {
            return Join(Replace(left, first, last, begin, node.begin, value, aggregate), index, right);
        }
        if (first >= node.end)
        {
            return Join(left, index, Replace(right, first, last, node.end, end, value, aggregate));
        }
        if (first == node.begin && last == node.end)
        {
            node.value = value;
            node.run_product = aggregate;
            Pull(index);
            return index;
        }
        auto before = first < node.begin ? KeepPrefix(left, first, begin) : left;
        auto after = last > node.end ? KeepSuffix(right, last, end) : right;
        if (first > node.begin)
        {
            if (last < node.end)
            {
                const auto new_node = Allocate(MakeRun(last, node.end, node.value, Power(node.value, node.end - last)));
                after = Join(0, new_node, after);
            }
            node.end = first;
            node.run_product = Power(node.value, node.end - node.begin);
            before = Join(before, index, 0);
        }
        else if (last < node.end)
        {
            node.begin = last;
            node.run_product = Power(node.value, node.end - node.begin);
            after = Join(0, index, after);
        }
        else
        {
            Release(index);
        }
        return Join(before, Allocate(MakeRun(first, last, value, aggregate)), after);
    }

    // 境界を含む経路だけをたどる。左部分木の接尾辞は前に、右部分木の接頭辞は後ろに合成する。
    template <bool Prefix>
    [[nodiscard]] S Side(Index index, std::uint64_t cut, S result) const noexcept
    {
        for (;;)
        {
            const auto &node = At(index);
            if (Prefix ? cut <= node.begin : cut >= node.end)
            {
                index = Prefix ? node.left : node.right;
                continue;
            }
            const bool full = Prefix ? cut >= node.end : cut <= node.begin;
            auto part = full ? node.run_product : Power(node.value, Prefix ? cut - node.begin : node.end - cut);
            if constexpr (Prefix)
            {
                if (node.left)
                {
                    part = Product(At(node.left).aggregate, part);
                }
                result = Product(result, part);
                if (cut <= node.end)
                {
                    return result;
                }
                index = node.right;
            }
            else
            {
                if (node.right)
                {
                    part = Product(part, At(node.right).aggregate);
                }
                result = Product(part, result);
                if (cut >= node.begin)
                {
                    return result;
                }
                index = node.left;
            }
        }
    }

    [[nodiscard]] S Fold(Index index, std::uint64_t left, std::uint64_t right,
                         std::uint64_t begin, std::uint64_t end) const noexcept
    {
        const auto &node = At(index);
        if (left == begin && right == end)
        {
            return node.aggregate;
        }
        if (right <= node.begin)
        {
            return Fold(node.left, left, right, begin, node.begin);
        }
        if (node.end <= left)
        {
            return Fold(node.right, left, right, node.end, end);
        }

        auto aggregate = left <= node.begin && node.end <= right
                             ? node.run_product
                             : Power(node.value, std::min(right, node.end) - std::max(left, node.begin));
        if (left < node.begin)
        {
            aggregate = left == begin ? Product(At(node.left).aggregate, aggregate)
                                      : Side<false>(node.left, left, aggregate);
        }
        if (node.end < right)
        {
            aggregate = right == end ? Product(aggregate, At(node.right).aggregate)
                                     : Side<true>(node.right, right, aggregate);
        }
        return aggregate;
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
