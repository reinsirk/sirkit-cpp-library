// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Persistent_Affine_Sequence.cpp
// 参考: https://img.atcoder.jp/arc030/editorial.pdf
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/persistent_affine_sequence.md
//
// API一覧
// PersistentAffineSequence: std::vectorを渡して要素型を推論できる。
// PersistentAffineSequence<T>(values): 数列を構築。O(n)時間・領域。空列はPersistentAffineSequence<T>()。
// size()/empty()/total(): 要素数、空判定、全体和。O(1)。sum(l,r): [l,r)の和。O(log(n+1))、ノード追加なし。
// affine(l,r,a,b): [l,r)の各xをa*x+bにする。reverse(l,r): [l,r)を反転する。
// slice(l,r): [l,r)だけを取り出す。split(k): [0,k)と[k,n)の組に分ける。
// concat(other): 後ろに別の列を連結。replace(l,r,other): [l,r)を別の列で置き換える。長さの異なる列も可。
// copy_from(l,r,other): 別の列の同じ添字の範囲で[l,r)を置き換える。
// 更新・切り出しは元の列を保存し、新しい列を返す。時間・新規ノード数O(log(n+m+1))。mは連結・置換する列の長さ。
// コピーはノードを共有しO(1)。最後の参照を失ったノードは解放。移動元は空。
// 0始まりの半開区間。要素数はINT_MAX以下。T{0}, T{1}, 加算、乗算が使え、Tで要素数と演算の中間値を表現できること。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PERSISTENT_AFFINE_SEQUENCE_DEFINED
#define SIRKIT_PERSISTENT_AFFINE_SEQUENCE_DEFINED

template <class T>
class PersistentAffineSequence
{
    struct Affine
    {
        T multiplier = T(1);
        T increment = T(0);

        T Sum(const T &value, std::size_t count) const
        {
            return multiplier * value + increment * T(count);
        }
    };

    // 共有する節点は変更しない。各版の根と、親から子を指す辺に和と遅延情報を置く。
    static constexpr unsigned kBlock = 64;
    struct Node
    {
    };
    struct BranchNode;
    struct Element : Node
    {
        T value = T(0);
    };
    struct Leaf : Node
    {
        std::vector<T> data;

        explicit Leaf(std::vector<T> values) : data(std::move(values))
        {
        }
    };

    struct Tree
    {
        std::shared_ptr<const Node> node;
        T sum = T(0);
        Affine affine;
        unsigned length = 0;
        unsigned char height = 0;
        bool has_affine = false;
        bool reverse = false;
        unsigned char offset = 0;

        explicit operator bool() const
        {
            return length != 0;
        }

        // 高さ1の葉では配列を使う。1要素なら和だけでもよい。切り出した葉は反転前の先頭位置を覚える。
        const T &Value(unsigned i) const
        {
            if constexpr (std::is_move_assignable_v<T>)
            {
                return static_cast<const Element *>(node.get())[i].value;
            }
            else
            {
                return static_cast<const Leaf &>(*node).data[i];
            }
        }

        const BranchNode &BranchData() const
        {
            return static_cast<const BranchNode &>(*node);
        }

        T At(unsigned i) const
        {
            if (length == 1)
            {
                return sum;
            }
            const T &value = Value(offset + (reverse ? length - 1 - i : i));
            return has_affine ? affine.multiplier * value + affine.increment : value;
        }
    };

    struct BranchNode : Node
    {
        Tree left;
        Tree right;

        BranchNode(const Tree &a, const Tree &b) : left(a), right(b)
        {
        }
    };

public:
    PersistentAffineSequence() = default;

    explicit PersistentAffineSequence(std::span<const T> values)
        : PersistentAffineSequence(BuildChecked(values))
    {
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return root_ ? root_->length : 0;
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return !root_;
    }

    [[nodiscard]] T total() const
    {
        return root_ ? root_->sum : T(0);
    }

    [[nodiscard]] T sum(std::size_t left, std::size_t right) const
    {
        CheckRange(left, right);
        return left == right ? T(0) : RangeSum(*root_, left, right, false);
    }

    [[nodiscard]] PersistentAffineSequence affine(std::size_t left, std::size_t right, const T &a, const T &b) const
    {
        CheckRange(left, right);
        if (left == right)
        {
            return *this;
        }
        return PersistentAffineSequence(TransformRange(*root_, left, right, {a, b}));
    }

    [[nodiscard]] PersistentAffineSequence reverse(std::size_t left, std::size_t right) const
    {
        CheckRange(left, right);
        if (right - left <= 1)
        {
            return *this;
        }
        return PersistentAffineSequence(ReverseRange(*root_, left, right));
    }

    [[nodiscard]] PersistentAffineSequence slice(std::size_t left, std::size_t right) const
    {
        CheckRange(left, right);
        if (left == right)
        {
            return {};
        }
        return PersistentAffineSequence(Slice(*root_, left, right));
    }

    [[nodiscard]] std::pair<PersistentAffineSequence, PersistentAffineSequence> split(std::size_t position) const
    {
        CheckRange(0, position);
        auto [prefix, suffix] = Split(Root(), position);
        return {PersistentAffineSequence(std::move(prefix)), PersistentAffineSequence(std::move(suffix))};
    }

    [[nodiscard]] PersistentAffineSequence concat(const PersistentAffineSequence &other) const
    {
        CheckSize(size() + other.size());
        return PersistentAffineSequence(Join(Root(), other.Root()));
    }

    [[nodiscard]] PersistentAffineSequence replace(std::size_t left, std::size_t right, const PersistentAffineSequence &other) const
    {
        CheckRange(left, right);
        CheckSize(size() - (right - left) + other.size());
        return PersistentAffineSequence(Replace(Root(), left, right, other.Root()));
    }

    [[nodiscard]] PersistentAffineSequence copy_from(std::size_t left, std::size_t right, const PersistentAffineSequence &other) const
    {
        CheckRange(left, right);
        other.CheckRange(left, right);
        if (left == right || root_ == other.root_)
        {
            return *this;
        }
        // 高さや分割位置が合わなければ、途中まで作った結果を捨てて根から結合し直す。
        if (size() == other.size())
        {
            if (left == 0 && right == size())
            {
                return other;
            }
            auto copied = CopyAligned(*root_, *other.root_, left, right);
            if (copied)
            {
                return PersistentAffineSequence(std::move(copied));
            }
        }
        return PersistentAffineSequence(Replace(*root_, left, right, Slice(*other.root_, left, right)));
    }

private:
    std::shared_ptr<const Tree> root_;

    Tree Root() const
    {
        return root_ ? *root_ : Tree{};
    }

    explicit PersistentAffineSequence(Tree root) : root_(root ? std::make_shared<const Tree>(std::move(root)) : nullptr)
    {
    }

    static void CheckSize(std::size_t length)
    {
        if (length > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        {
            throw std::length_error("PersistentAffineSequence: too many elements");
        }
    }

    void CheckRange([[maybe_unused]] std::size_t left, [[maybe_unused]] std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size())
        {
            throw std::out_of_range("PersistentAffineSequence: range");
        }
#endif
    }

    static T SumValues(const Tree &node, unsigned start, unsigned count)
    {
        if constexpr (std::is_move_assignable_v<T>)
        {
            T sum = node.Value(start);
            for (unsigned i = 1; i < count; ++i)
            {
                sum = sum + node.Value(start + i);
            }
            return sum;
        }
        else
        {
            // 構築と照会だけなら、加算できるが代入できない型でも使える。
            if (count == 1)
            {
                return node.Value(start);
            }
            const auto mid = count / 2;
            return SumValues(node, start, mid) + SumValues(node, start + mid, count - mid);
        }
    }

    template <class F>
    static Tree MakeLeaf(unsigned count, F value)
    {
        if (count == 1)
        {
            return {nullptr, value(0), {}, 1, 1};
        }
        // 配列と共有の管理情報をまとめて確保する。node は先頭要素の基底を指し、配列全体を所有する。
        auto values = std::make_shared<Element[]>(count);
        for (unsigned i = 0; i < count; ++i)
        {
            values[i].value = value(i);
        }
        Tree leaf{std::shared_ptr<const Node>(values, values.get()), T(0), {}, count, 1};
        leaf.sum = SumValues(leaf, 0, count);
        return leaf;
    }

    static T Partial(const Tree &node, unsigned left, unsigned right)
    {
        const auto start = node.offset + (node.reverse ? node.length - right : left);
        const T sum = SumValues(node, start, right - left);
        return node.has_affine ? node.affine.Sum(sum, right - left) : sum;
    }

    static Tree SliceBlock(Tree node, unsigned left, unsigned right)
    {
        node.sum = Partial(node, left, right);
        node.offset += node.reverse ? node.length - right : left;
        node.length = right - left;
        return node;
    }

    static Tree Branch(const Tree &left, const Tree &right)
    {
        return {std::make_shared<const BranchNode>(left, right), left.sum + right.sum, {},
                left.length + right.length, static_cast<unsigned char>(1 + std::max(left.height, right.height))};
    }

    static Tree Build(std::span<const T> values)
    {
        if (values.size() > kBlock)
        {
            const auto half = values.size() / 2;
            return Branch(Build(values.first(half)), Build(values.subspan(half)));
        }
        const auto count = static_cast<unsigned>(values.size());
        if constexpr (std::is_move_assignable_v<T>)
        {
            return MakeLeaf(count, [&](unsigned i)
                            {
                                return T(values[i]);
                            });
        }
        else
        {
            const auto data = std::make_shared<const Leaf>(std::vector<T>(values.begin(), values.end()));
            const Tree leaf{data, T(0), {}, count, 1};
            return {data, SumValues(leaf, 0, count), {}, count, 1};
        }
    }

    static Tree BuildChecked(std::span<const T> values)
    {
        CheckSize(values.size());
        return values.empty() ? Tree{} : Build(values);
    }

    static Tree Transform(Tree node, const Affine &f)
    {
        node.sum = f.Sum(node.sum, node.length);
        // 1要素には変換を蓄積しない。値が0でも倍率だけが増え続けるのを避ける。
        if (node.length == 1)
        {
            return {nullptr, node.sum, {}, 1, 1};
        }
        node.affine = {f.multiplier * node.affine.multiplier,
                       f.multiplier * node.affine.increment + f.increment};
        node.has_affine = true;
        return node;
    }

    static Tree Reverse(Tree node)
    {
        node.reverse = !node.reverse;
        return node;
    }

    static std::pair<Tree, Tree> Children(const Tree &node)
    {
        const auto &parts = node.BranchData();
        auto left = node.reverse ? Reverse(parts.right) : parts.left;
        auto right = node.reverse ? Reverse(parts.left) : parts.right;
        if (node.has_affine)
        {
            left = Transform(std::move(left), node.affine);
            right = Transform(std::move(right), node.affine);
        }
        return {std::move(left), std::move(right)};
    }

    static Tree Balance(const Tree &left, const Tree &right)
    {
        if (left.height > right.height + 1)
        {
            auto [outer, inner] = Children(left);
            if (outer.height >= inner.height)
            {
                return Branch(outer, Branch(inner, right));
            }
            auto [a, b] = Children(inner);
            return Branch(Branch(outer, a), Branch(b, right));
        }
        if (right.height > left.height + 1)
        {
            auto [inner, outer] = Children(right);
            if (outer.height >= inner.height)
            {
                return Branch(Branch(left, inner), outer);
            }
            auto [a, b] = Children(inner);
            return Branch(Branch(left, a), Branch(b, outer));
        }
        return Branch(left, right);
    }

    // 低い側と高さがそろうまで降り、戻りながら高さの差を1以内に保つ。
    static Tree Join(const Tree &left, const Tree &right)
    {
        if (!left)
        {
            return right;
        }
        if (!right)
        {
            return left;
        }
        if (left.height > right.height + 1)
        {
            auto [a, b] = Children(left);
            return Balance(a, Join(b, right));
        }
        if (right.height > left.height + 1)
        {
            auto [a, b] = Children(right);
            return Balance(Join(left, a), b);
        }
        // 小さい葉が隣り合うときは、1枚に収まる範囲でまとめる。
        if (left.height == 1 && right.height == 1 && left.length + right.length <= kBlock)
        {
            return MakeLeaf(left.length + right.length, [&](unsigned i)
                            {
                                return i < left.length ? left.At(i) : right.At(i - left.length);
                            });
        }
        return Branch(left, right);
    }

    static std::pair<Tree, Tree> Split(const Tree &node, std::size_t size)
    {
        if (size == 0)
        {
            return {Tree{}, node};
        }
        if (size == node.length)
        {
            return {node, Tree{}};
        }
        if (node.height == 1)
        {
            return {SliceBlock(node, 0, size), SliceBlock(node, size, node.length)};
        }
        auto [left, right] = Children(node);
        const auto left_size = left.length;
        if (size < left_size)
        {
            auto [a, b] = Split(left, size);
            return {std::move(a), Join(b, right)};
        }
        if (size > left_size)
        {
            auto [a, b] = Split(right, size - left_size);
            return {Join(left, a), std::move(b)};
        }
        return {std::move(left), std::move(right)};
    }

    static Tree ReverseRange(const Tree &node, std::size_t left, std::size_t right)
    {
        if (left == 0 && right == node.length)
        {
            return Reverse(node);
        }
        if (node.height == 1)
        {
            return MakeLeaf(node.length, [&](unsigned i)
                            {
                                return node.At(left <= i && i < right ? left + right - 1 - i : i);
                            });
        }
        auto [a, b] = Children(node);
        const auto mid = a.length;
        if (right <= mid)
        {
            return Join(ReverseRange(a, left, right), b);
        }
        if (left >= mid)
        {
            return Join(a, ReverseRange(b, left - mid, right - mid));
        }
        // 反転範囲が両方の子にまたがる。前半と後半をそれぞれ反転し、順序を入れ替える。
        auto [prefix, first] = Split(a, left);
        auto [second, tail] = Split(b, right - mid);
        return Join(Join(prefix, Reverse(second)), Join(Reverse(first), tail));
    }

    static Tree Slice(const Tree &node, std::size_t left, std::size_t right)
    {
        if (left == right)
        {
            return {};
        }
        if (left == 0 && right == node.length)
        {
            return node;
        }
        if (node.height == 1)
        {
            return SliceBlock(node, left, right);
        }
        auto [a, b] = Children(node);
        const auto mid = a.length;
        if (right <= mid)
        {
            return Slice(a, left, right);
        }
        if (left >= mid)
        {
            return Slice(b, left - mid, right - mid);
        }
        return Join(Slice(a, left, mid), Slice(b, 0, right - mid));
    }

    static Tree Replace(const Tree &node, std::size_t left, std::size_t right, const Tree &other)
    {
        return Join(Join(Slice(node, 0, left), other), Slice(node, right, node.length));
    }

    static Tree TransformRange(const Tree &node, std::size_t left, std::size_t right, const Affine &f)
    {
        if (left == 0 && right == node.length)
        {
            return Transform(node, f);
        }
        if (node.height == 1)
        {
            return MakeLeaf(node.length, [&](unsigned i) -> T
                            {
                                const T x = node.At(i);
                                return left <= i && i < right ? f.multiplier * x + f.increment : x;
                            });
        }
        auto [a, b] = Children(node);
        const auto mid = a.length;
        if (right <= mid)
        {
            return Branch(TransformRange(a, left, right, f), b);
        }
        if (left >= mid)
        {
            return Branch(a, TransformRange(b, left - mid, right - mid, f));
        }
        return Branch(TransformRange(a, left, mid, f), TransformRange(b, 0, right - mid, f));
    }

    // 同じ高さで返せる場合だけ直結する。非空区間の処理なので空の木を失敗の印にできる。
    static Tree CopyAligned(const Tree &target, const Tree &source, std::size_t left, std::size_t right)
    {
        if (target.height != source.height)
        {
            return {};
        }
        // 同じ葉でも切り出した位置や変換が異なれば、表す列は異なる。
        const bool same = target.node == source.node && target.offset == source.offset &&
                          !target.has_affine && !source.has_affine && target.reverse == source.reverse;
        if (same || (left == 0 && right == target.length))
        {
            return source;
        }
        if (target.height == 1)
        {
            return MakeLeaf(target.length, [&](unsigned i)
                            {
                                return (left <= i && i < right ? source : target).At(i);
                            });
        }
        const auto mid = (target.reverse ? target.BranchData().right : target.BranchData().left).length;
        if (mid != (source.reverse ? source.BranchData().right : source.BranchData().left).length)
        {
            return {};
        }
        auto [a, b] = Children(target);
        const auto [x, y] = Children(source);
        if (left < mid)
        {
            a = CopyAligned(a, x, left, std::min<std::size_t>(right, mid));
        }
        if (right > mid)
        {
            b = CopyAligned(b, y, left > mid ? left - mid : 0, right - mid);
        }
        return a && b ? Branch(a, b) : Tree{};
    }

    // 節点を作らずに和を読む。祖先から受け取る反転と、この辺の反転を合成する。
    static T RangeSum(const Tree &node, std::size_t left, std::size_t right, bool flip)
    {
        if (left == 0 && right == node.length)
        {
            return node.sum;
        }
        if (node.height == 1)
        {
            return flip ? Partial(node, node.length - right, node.length - left) : Partial(node, left, right);
        }
        const bool child_flip = flip != node.reverse;
        const auto &a = child_flip ? node.BranchData().right : node.BranchData().left;
        const auto &b = child_flip ? node.BranchData().left : node.BranchData().right;
        const auto mid = a.length;
        const T value = right <= mid
                            ? RangeSum(a, left, right, child_flip)
                        : left >= mid
                            ? RangeSum(b, left - mid, right - mid, child_flip)
                            : RangeSum(a, left, mid, child_flip) + RangeSum(b, 0, right - mid, child_flip);
        return node.has_affine ? node.affine.Sum(value, right - left) : value;
    }
};

template <class T, class Allocator>
PersistentAffineSequence(const std::vector<T, Allocator> &)
    -> PersistentAffineSequence<T>;
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
