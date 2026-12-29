#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 5deb0c05b1b1f1913cf4778088bc122c716e566f6fc3252e780a652b5bf13401
#define NDEBUG
// Verify: https://judge.yosupo.jp/problem/persistent_range_affine_range_sum
// Submission: https://judge.yosupo.jp/submission/428587

// Library: DataStructure/Persistent_Affine_Sequence.cpp
// SPDX-License-Identifier: CC0-1.0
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
// 0始まりの半開区間。要素数はINT_MAX以下。T{0}, T{1}, 加算、乗算が使え、要素数、合成した係数、演算の中間値をTで表せること。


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
            return multiplier * value + increment * T(static_cast<int>(count));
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
        if (left == 0 && right == size())
        {
            PersistentAffineSequence result;
            auto root = std::make_shared<Tree>(*root_);
            Apply(*root, {a, b});
            result.root_ = std::move(root);
            return result;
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
        if (left == 0 && right == size())
        {
            PersistentAffineSequence result;
            auto root = std::make_shared<Tree>(*root_);
            root->reverse = !root->reverse;
            result.root_ = std::move(root);
            return result;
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
        if (!root_)
        {
            return {};
        }
        auto [prefix, suffix] = Split(*root_, position);
        return {PersistentAffineSequence(std::move(prefix)), PersistentAffineSequence(std::move(suffix))};
    }

    [[nodiscard]] PersistentAffineSequence concat(const PersistentAffineSequence &other) const
    {
        CheckSize(size() + other.size());
        if (!root_)
        {
            return other;
        }
        if (!other.root_)
        {
            return *this;
        }
        return PersistentAffineSequence(Join(*root_, *other.root_));
    }

    [[nodiscard]] PersistentAffineSequence replace(std::size_t left, std::size_t right, const PersistentAffineSequence &other) const
    {
        CheckRange(left, right);
        CheckSize(size() - (right - left) + other.size());
        if (left == 0 && right == size())
        {
            return other;
        }
        if (other.root_)
        {
            return PersistentAffineSequence(Replace(*root_, left, right, *other.root_));
        }
        return PersistentAffineSequence(Replace(*root_, left, right, Tree{}));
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

    explicit PersistentAffineSequence(Tree root)
        : root_(root ? std::make_shared<const Tree>(std::move(root)) : nullptr)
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
            unsigned i = 1;
            // 加算の順序は変えず、4 要素ごとに反復する。
            for (; i + 3 < count; i += 4)
            {
                sum = sum + node.Value(start + i);
                sum = sum + node.Value(start + i + 1);
                sum = sum + node.Value(start + i + 2);
                sum = sum + node.Value(start + i + 3);
            }
            for (; i < count; ++i)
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

    // 配列と共有の管理情報をまとめて確保する。書き込みを終えてから合計を求める。
    template <class F>
    static Tree Assemble(unsigned count, F f)
    {
        auto values = std::make_shared<Element[]>(count);
        auto *data = values.get();
        f(data);
        Tree leaf{std::shared_ptr<const Node>(std::move(values), data), T(0), {}, count, 1};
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
        return {std::make_shared<const BranchNode>(left, right), T(left.sum + right.sum), {},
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
            if (count == 1)
            {
                return {nullptr, T(values[0]), {}, 1, 1};
            }
            return Assemble(count, [&](Element *out)
                            {
                                for (unsigned i = 0; i < count; ++i)
                                {
                                    out[i].value = T(values[i]);
                                }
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

    static void Apply(Tree &node, const Affine &f)
    {
        node.sum = f.Sum(node.sum, node.length);
        // 1要素には変換を蓄積しない。値が0でも倍率だけが増え続けるのを避ける。
        if (node.length == 1)
        {
            node = Tree{nullptr, node.sum, {}, 1, 1};
            return;
        }
        node.affine = {T(f.multiplier * node.affine.multiplier),
                       T(f.multiplier * node.affine.increment + f.increment)};
        node.has_affine = true;
    }

    static Tree Transform(Tree node, const Affine &f)
    {
        Apply(node, f);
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
        std::pair<Tree, Tree> result{node.reverse ? parts.right : parts.left, node.reverse ? parts.left : parts.right};
        auto &[left, right] = result;
        if (node.reverse)
        {
            left.reverse = !left.reverse;
            right.reverse = !right.reverse;
        }
        if (node.has_affine)
        {
            Apply(left, node.affine);
            Apply(right, node.affine);
        }
        return result;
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

    // 葉から半開区間を連続領域へ書き出す。反転とアフィン変換の有無は区間ごとに判定する。
    static void Write(Element *out, const Tree &node, unsigned left, unsigned right, bool reverse = false)
    {
        if (left == right)
        {
            return;
        }
        if (node.length == 1)
        {
            out->value = T(node.sum);
            return;
        }
        const auto at = node.offset + (node.reverse ? node.length - right : left);
        const auto *src = static_cast<const Element *>(node.node.get()) + at;
        const auto n = right - left;
        if (node.reverse == reverse)
        {
            if (node.has_affine)
            {
                for (unsigned i = 0; i < n; ++i)
                {
                    out[i].value = node.affine.multiplier * src[i].value + node.affine.increment;
                }
            }
            else
            {
                for (unsigned i = 0; i < n; ++i)
                {
                    out[i].value = T(src[i].value);
                }
            }
        }
        else
        {
            if (node.has_affine)
            {
                for (unsigned i = 0; i < n; ++i)
                {
                    out[i].value = node.affine.multiplier * src[n - 1 - i].value + node.affine.increment;
                }
            }
            else
            {
                for (unsigned i = 0; i < n; ++i)
                {
                    out[i].value = T(src[n - 1 - i].value);
                }
            }
        }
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
            return Assemble(left.length + right.length, [&](Element *out)
                            {
                                Write(out, left, 0, left.length);
                                Write(out + left.length, right, 0, right.length);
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
            return Assemble(node.length, [&](Element *out)
                            {
                                Write(out, node, 0, left);
                                Write(out + left, node, left, right, true);
                                Write(out + right, node, right, node.length);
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
        if (node.height == 1 && other.height <= 1 && node.length + other.length - (right - left) <= kBlock)
        {
            if (left == 0 && right == node.length)
            {
                return other;
            }
            return Assemble(node.length + other.length - (right - left), [&](Element *out)
                            {
                                Write(out, node, 0, left);
                                Write(out + left, other, 0, other.length);
                                Write(out + left + other.length, node, right, node.length);
                            });
        }
        // 置換範囲が片方の子に収まれば、その子だけをたどる。
        // 両端の切り出しをまとめて行うのは、置換先の木が十分に高い場合だけにする。
        // それ以外はこの段でつなぎ、復路で挿入した木の深いところまで何度もたどらずに済ませる。
        constexpr unsigned cutoff = 4;
        if (node.height > cutoff && node.height >= other.height + cutoff)
        {
            auto [a, b] = Children(node);
            const auto mid = a.length;
            if (right <= mid)
            {
                return Join(Replace(a, left, right, other), b);
            }
            if (left >= mid)
            {
                return Join(a, Replace(b, left - mid, right - mid, other));
            }
            return Join(Join(Slice(a, 0, left), other), Slice(b, right - mid, b.length));
        }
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
            return Assemble(node.length, [&](Element *out)
                            {
                                Write(out, node, 0, node.length);
                                for (unsigned i = left; i < right; ++i)
                                {
                                    out[i].value = f.multiplier * out[i].value + f.increment;
                                }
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
            return Assemble(target.length, [&](Element *out)
                            {
                                Write(out, target, 0, left);
                                Write(out + left, source, left, right);
                                Write(out + right, target, right, target.length);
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


// ACL: atcoder/modint
#ifndef ATCODER_MODINT_HPP
#define ATCODER_MODINT_HPP 1

#include <cassert>
#include <numeric>
#include <type_traits>

#ifdef _MSC_VER
#include <intrin.h>
#endif

// ACL: atcoder/internal_math
#ifndef ATCODER_INTERNAL_MATH_HPP
#define ATCODER_INTERNAL_MATH_HPP 1

#include <utility>

#ifdef _MSC_VER
#include <intrin.h>
#endif

namespace atcoder {

namespace internal {

// @param m `1 <= m`
// @return x mod m
constexpr long long safe_mod(long long x, long long m) {
    x %= m;
    if (x < 0) x += m;
    return x;
}

// Fast modular multiplication by barrett reduction
// Reference: https://en.wikipedia.org/wiki/Barrett_reduction
// NOTE: reconsider after Ice Lake
struct barrett {
    unsigned int _m;
    unsigned long long im;

    // @param m `1 <= m`
    explicit barrett(unsigned int m) : _m(m), im((unsigned long long)(-1) / m + 1) {}

    // @return m
    unsigned int umod() const { return _m; }

    // @param a `0 <= a < m`
    // @param b `0 <= b < m`
    // @return `a * b % m`
    unsigned int mul(unsigned int a, unsigned int b) const {
        // [1] m = 1
        // a = b = im = 0, so okay

        // [2] m >= 2
        // im = ceil(2^64 / m)
        // -> im * m = 2^64 + r (0 <= r < m)
        // let z = a*b = c*m + d (0 <= c, d < m)
        // a*b * im = (c*m + d) * im = c*(im*m) + d*im = c*2^64 + c*r + d*im
        // c*r + d*im < m * m + m * im < m * m + 2^64 + m <= 2^64 + m * (m + 1) < 2^64 * 2
        // ((ab * im) >> 64) == c or c + 1
        unsigned long long z = a;
        z *= b;
#ifdef _MSC_VER
        unsigned long long x;
        _umul128(z, im, &x);
#else
        unsigned long long x =
            (unsigned long long)(((unsigned __int128)(z)*im) >> 64);
#endif
        unsigned long long y = x * _m;
        return (unsigned int)(z - y + (z < y ? _m : 0));
    }
};

// @param n `0 <= n`
// @param m `1 <= m`
// @return `(x ** n) % m`
constexpr long long pow_mod_constexpr(long long x, long long n, int m) {
    if (m == 1) return 0;
    unsigned int _m = (unsigned int)(m);
    unsigned long long r = 1;
    unsigned long long y = safe_mod(x, m);
    while (n) {
        if (n & 1) r = (r * y) % _m;
        y = (y * y) % _m;
        n >>= 1;
    }
    return r;
}

// Reference:
// M. Forisek and J. Jancina,
// Fast Primality Testing for Integers That Fit into a Machine Word
// @param n `0 <= n`
constexpr bool is_prime_constexpr(int n) {
    if (n <= 1) return false;
    if (n == 2 || n == 7 || n == 61) return true;
    if (n % 2 == 0) return false;
    long long d = n - 1;
    while (d % 2 == 0) d /= 2;
    constexpr long long bases[3] = {2, 7, 61};
    for (long long a : bases) {
        long long t = d;
        long long y = pow_mod_constexpr(a, t, n);
        while (t != n - 1 && y != 1 && y != n - 1) {
            y = y * y % n;
            t <<= 1;
        }
        if (y != n - 1 && t % 2 == 0) {
            return false;
        }
    }
    return true;
}
template <int n> constexpr bool is_prime = is_prime_constexpr(n);

// @param b `1 <= b`
// @return pair(g, x) s.t. g = gcd(a, b), xa = g (mod b), 0 <= x < b/g
constexpr std::pair<long long, long long> inv_gcd(long long a, long long b) {
    a = safe_mod(a, b);
    if (a == 0) return {b, 0};

    // Contracts:
    // [1] s - m0 * a = 0 (mod b)
    // [2] t - m1 * a = 0 (mod b)
    // [3] s * |m1| + t * |m0| <= b
    long long s = b, t = a;
    long long m0 = 0, m1 = 1;

    while (t) {
        long long u = s / t;
        s -= t * u;
        m0 -= m1 * u;  // |m1 * u| <= |m1| * s <= b

        // [3]:
        // (s - t * u) * |m1| + t * |m0 - m1 * u|
        // <= s * |m1| - t * u * |m1| + t * (|m0| + |m1| * u)
        // = s * |m1| + t * |m0| <= b

        auto tmp = s;
        s = t;
        t = tmp;
        tmp = m0;
        m0 = m1;
        m1 = tmp;
    }
    // by [3]: |m0| <= b/g
    // by g != b: |m0| < b/g
    if (m0 < 0) m0 += b / s;
    return {s, m0};
}

// Compile time primitive root
// @param m must be prime
// @return primitive root (and minimum in now)
constexpr int primitive_root_constexpr(int m) {
    if (m == 2) return 1;
    if (m == 167772161) return 3;
    if (m == 469762049) return 3;
    if (m == 754974721) return 11;
    if (m == 998244353) return 3;
    int divs[20] = {};
    divs[0] = 2;
    int cnt = 1;
    int x = (m - 1) / 2;
    while (x % 2 == 0) x /= 2;
    for (int i = 3; (long long)(i)*i <= x; i += 2) {
        if (x % i == 0) {
            divs[cnt++] = i;
            while (x % i == 0) {
                x /= i;
            }
        }
    }
    if (x > 1) {
        divs[cnt++] = x;
    }
    for (int g = 2;; g++) {
        bool ok = true;
        for (int i = 0; i < cnt; i++) {
            if (pow_mod_constexpr(g, (m - 1) / divs[i], m) == 1) {
                ok = false;
                break;
            }
        }
        if (ok) return g;
    }
}
template <int m> constexpr int primitive_root = primitive_root_constexpr(m);

// @param n `n < 2^32`
// @param m `1 <= m < 2^32`
// @return sum_{i=0}^{n-1} floor((ai + b) / m) (mod 2^64)
unsigned long long floor_sum_unsigned(unsigned long long n,
                                      unsigned long long m,
                                      unsigned long long a,
                                      unsigned long long b) {
    unsigned long long ans = 0;
    while (true) {
        if (a >= m) {
            ans += n * (n - 1) / 2 * (a / m);
            a %= m;
        }
        if (b >= m) {
            ans += n * (b / m);
            b %= m;
        }

        unsigned long long y_max = a * n + b;
        if (y_max < m) break;
        // y_max < m * (n + 1)
        // floor(y_max / m) <= n
        n = (unsigned long long)(y_max / m);
        b = (unsigned long long)(y_max % m);
        std::swap(m, a);
    }
    return ans;
}

}  // namespace internal

}  // namespace atcoder

#endif  // ATCODER_INTERNAL_MATH_HPP

// ACL: atcoder/internal_type_traits
#ifndef ATCODER_INTERNAL_TYPE_TRAITS_HPP
#define ATCODER_INTERNAL_TYPE_TRAITS_HPP 1

#include <cassert>
#include <numeric>
#include <type_traits>

namespace atcoder {

namespace internal {

#ifndef _MSC_VER
template <class T>
using is_signed_int128 =
    typename std::conditional<std::is_same<T, __int128_t>::value ||
                                  std::is_same<T, __int128>::value,
                              std::true_type,
                              std::false_type>::type;

template <class T>
using is_unsigned_int128 =
    typename std::conditional<std::is_same<T, __uint128_t>::value ||
                                  std::is_same<T, unsigned __int128>::value,
                              std::true_type,
                              std::false_type>::type;

template <class T>
using make_unsigned_int128 =
    typename std::conditional<std::is_same<T, __int128_t>::value,
                              __uint128_t,
                              unsigned __int128>;

template <class T>
using is_integral = typename std::conditional<std::is_integral<T>::value ||
                                                  is_signed_int128<T>::value ||
                                                  is_unsigned_int128<T>::value,
                                              std::true_type,
                                              std::false_type>::type;

template <class T>
using is_signed_int = typename std::conditional<(is_integral<T>::value &&
                                                 std::is_signed<T>::value) ||
                                                    is_signed_int128<T>::value,
                                                std::true_type,
                                                std::false_type>::type;

template <class T>
using is_unsigned_int =
    typename std::conditional<(is_integral<T>::value &&
                               std::is_unsigned<T>::value) ||
                                  is_unsigned_int128<T>::value,
                              std::true_type,
                              std::false_type>::type;

template <class T>
using to_unsigned = typename std::conditional<
    is_signed_int128<T>::value,
    make_unsigned_int128<T>,
    typename std::conditional<std::is_signed<T>::value,
                              std::make_unsigned<T>,
                              std::common_type<T>>::type>::type;

#else

template <class T> using is_integral = typename std::is_integral<T>;

template <class T>
using is_signed_int =
    typename std::conditional<is_integral<T>::value && std::is_signed<T>::value,
                              std::true_type,
                              std::false_type>::type;

template <class T>
using is_unsigned_int =
    typename std::conditional<is_integral<T>::value &&
                                  std::is_unsigned<T>::value,
                              std::true_type,
                              std::false_type>::type;

template <class T>
using to_unsigned = typename std::conditional<is_signed_int<T>::value,
                                              std::make_unsigned<T>,
                                              std::common_type<T>>::type;

#endif

template <class T>
using is_signed_int_t = std::enable_if_t<is_signed_int<T>::value>;

template <class T>
using is_unsigned_int_t = std::enable_if_t<is_unsigned_int<T>::value>;

template <class T> using to_unsigned_t = typename to_unsigned<T>::type;

}  // namespace internal

}  // namespace atcoder

#endif  // ATCODER_INTERNAL_TYPE_TRAITS_HPP

namespace atcoder {

namespace internal {

struct modint_base {};
struct static_modint_base : modint_base {};

template <class T> using is_modint = std::is_base_of<modint_base, T>;
template <class T> using is_modint_t = std::enable_if_t<is_modint<T>::value>;

}  // namespace internal

template <int m, std::enable_if_t<(1 <= m)>* = nullptr>
struct static_modint : internal::static_modint_base {
    using mint = static_modint;

  public:
    static constexpr int mod() { return m; }
    static mint raw(int v) {
        mint x;
        x._v = v;
        return x;
    }

    static_modint() : _v(0) {}
    template <class T, internal::is_signed_int_t<T>* = nullptr>
    static_modint(T v) {
        long long x = (long long)(v % (long long)(umod()));
        if (x < 0) x += umod();
        _v = (unsigned int)(x);
    }
    template <class T, internal::is_unsigned_int_t<T>* = nullptr>
    static_modint(T v) {
        _v = (unsigned int)(v % umod());
    }

    int val() const { return _v; }

    mint& operator++() {
        _v++;
        if (_v == umod()) _v = 0;
        return *this;
    }
    mint& operator--() {
        if (_v == 0) _v = umod();
        _v--;
        return *this;
    }
    mint operator++(int) {
        mint result = *this;
        ++*this;
        return result;
    }
    mint operator--(int) {
        mint result = *this;
        --*this;
        return result;
    }

    mint& operator+=(const mint& rhs) {
        _v += rhs._v;
        if (_v >= umod()) _v -= umod();
        return *this;
    }
    mint& operator-=(const mint& rhs) {
        _v -= rhs._v;
        if (_v >= umod()) _v += umod();
        return *this;
    }
    mint& operator*=(const mint& rhs) {
        unsigned long long z = _v;
        z *= rhs._v;
        _v = (unsigned int)(z % umod());
        return *this;
    }
    mint& operator/=(const mint& rhs) { return *this = *this * rhs.inv(); }

    mint operator+() const { return *this; }
    mint operator-() const { return mint() - *this; }

    mint pow(long long n) const {
        assert(0 <= n);
        mint x = *this, r = 1;
        while (n) {
            if (n & 1) r *= x;
            x *= x;
            n >>= 1;
        }
        return r;
    }
    mint inv() const {
        if (prime) {
            assert(_v);
            return pow(umod() - 2);
        } else {
            auto eg = internal::inv_gcd(_v, m);
            assert(eg.first == 1);
            return eg.second;
        }
    }

    friend mint operator+(const mint& lhs, const mint& rhs) {
        return mint(lhs) += rhs;
    }
    friend mint operator-(const mint& lhs, const mint& rhs) {
        return mint(lhs) -= rhs;
    }
    friend mint operator*(const mint& lhs, const mint& rhs) {
        return mint(lhs) *= rhs;
    }
    friend mint operator/(const mint& lhs, const mint& rhs) {
        return mint(lhs) /= rhs;
    }
    friend bool operator==(const mint& lhs, const mint& rhs) {
        return lhs._v == rhs._v;
    }
    friend bool operator!=(const mint& lhs, const mint& rhs) {
        return lhs._v != rhs._v;
    }

  private:
    unsigned int _v;
    static constexpr unsigned int umod() { return m; }
    static constexpr bool prime = internal::is_prime<m>;
};

template <int id> struct dynamic_modint : internal::modint_base {
    using mint = dynamic_modint;

  public:
    static int mod() { return (int)(bt.umod()); }
    static void set_mod(int m) {
        assert(1 <= m);
        bt = internal::barrett(m);
    }
    static mint raw(int v) {
        mint x;
        x._v = v;
        return x;
    }

    dynamic_modint() : _v(0) {}
    template <class T, internal::is_signed_int_t<T>* = nullptr>
    dynamic_modint(T v) {
        long long x = (long long)(v % (long long)(mod()));
        if (x < 0) x += mod();
        _v = (unsigned int)(x);
    }
    template <class T, internal::is_unsigned_int_t<T>* = nullptr>
    dynamic_modint(T v) {
        _v = (unsigned int)(v % mod());
    }

    int val() const { return _v; }

    mint& operator++() {
        _v++;
        if (_v == umod()) _v = 0;
        return *this;
    }
    mint& operator--() {
        if (_v == 0) _v = umod();
        _v--;
        return *this;
    }
    mint operator++(int) {
        mint result = *this;
        ++*this;
        return result;
    }
    mint operator--(int) {
        mint result = *this;
        --*this;
        return result;
    }

    mint& operator+=(const mint& rhs) {
        _v += rhs._v;
        if (_v >= umod()) _v -= umod();
        return *this;
    }
    mint& operator-=(const mint& rhs) {
        _v += mod() - rhs._v;
        if (_v >= umod()) _v -= umod();
        return *this;
    }
    mint& operator*=(const mint& rhs) {
        _v = bt.mul(_v, rhs._v);
        return *this;
    }
    mint& operator/=(const mint& rhs) { return *this = *this * rhs.inv(); }

    mint operator+() const { return *this; }
    mint operator-() const { return mint() - *this; }

    mint pow(long long n) const {
        assert(0 <= n);
        mint x = *this, r = 1;
        while (n) {
            if (n & 1) r *= x;
            x *= x;
            n >>= 1;
        }
        return r;
    }
    mint inv() const {
        auto eg = internal::inv_gcd(_v, mod());
        assert(eg.first == 1);
        return eg.second;
    }

    friend mint operator+(const mint& lhs, const mint& rhs) {
        return mint(lhs) += rhs;
    }
    friend mint operator-(const mint& lhs, const mint& rhs) {
        return mint(lhs) -= rhs;
    }
    friend mint operator*(const mint& lhs, const mint& rhs) {
        return mint(lhs) *= rhs;
    }
    friend mint operator/(const mint& lhs, const mint& rhs) {
        return mint(lhs) /= rhs;
    }
    friend bool operator==(const mint& lhs, const mint& rhs) {
        return lhs._v == rhs._v;
    }
    friend bool operator!=(const mint& lhs, const mint& rhs) {
        return lhs._v != rhs._v;
    }

  private:
    unsigned int _v;
    static internal::barrett bt;
    static unsigned int umod() { return bt.umod(); }
};
template <int id> internal::barrett dynamic_modint<id>::bt(998244353);

using modint998244353 = static_modint<998244353>;
using modint1000000007 = static_modint<1000000007>;
using modint = dynamic_modint<-1>;

namespace internal {

template <class T>
using is_static_modint = std::is_base_of<internal::static_modint_base, T>;

template <class T>
using is_static_modint_t = std::enable_if_t<is_static_modint<T>::value>;

template <class> struct is_dynamic_modint : public std::false_type {};
template <int id>
struct is_dynamic_modint<dynamic_modint<id>> : public std::true_type {};

template <class T>
using is_dynamic_modint_t = std::enable_if_t<is_dynamic_modint<T>::value>;

}  // namespace internal

}  // namespace atcoder

#endif  // ATCODER_MODINT_HPP

#include <vector>

int main()
{
    using Mint = atcoder::modint998244353;
    using Sequence = sirkit::PersistentAffineSequence<Mint>;
    int n = 0, q = 0;
    verify_in >> n >> q;
    std::vector<Mint> values(n);
    for (auto &value : values)
    {
        int x = 0;
        verify_in >> x;
        value = Mint::raw(x);
    }
    std::vector<Sequence> versions(q + 1);
    versions[0] = Sequence(values);
    for (int i = 1; i <= q; ++i)
    {
        int type = 0, base = 0;
        verify_in >> type >> base;
        ++base;
        int source = 0;
        if (type == 1)
        {
            verify_in >> source;
            ++source;
        }
        int left = 0, right = 0;
        verify_in >> left >> right;
        if (type == 0)
        {
            int b = 0, c = 0;
            verify_in >> b >> c;
            versions[i] = versions[base].affine(left, right, Mint::raw(b), Mint::raw(c));
        }
        else if (type == 1)
        {
            versions[i] = versions[base].copy_from(left, right, versions[source]);
        }
        else
        {
            verify_out << versions[base].sum(left, right).val() << '\n';
        }
    }
}
