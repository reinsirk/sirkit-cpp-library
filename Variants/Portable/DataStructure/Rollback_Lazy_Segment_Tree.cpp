// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Rollback_Lazy_Segment_Tree.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/rollback_lazy_segment_tree.md
//
// API一覧
// RollbackLazySegmentTree<S,F,op,identity,mapping,composition,can_skip>(n/values): n 個の単位元または初期列を指定。O(n+1) 時間・領域。
// snapshot(): 現在の履歴の位置。O(1)。rollback(s): 同じ履歴上の s まで戻す。取り消す記録数を k として O(k+1) 以内。
// clear_history(): 値を保って履歴をすべて破棄。以前の位置は無効。履歴の長さを h として O(h+1) 以内。
// apply(l,r,f)/apply(i,f): 半開区間 [l,r) または 1 点に作用を適用。set(i,x): 1 点を代入。償却 O(log(n+1)) 時間。
// prod(l,r)/get(i): 区間の集約または 1 点の値。O(log(n+1))。all_prod()/size()/empty(): 全体の集約・長さ・空判定。O(1)。
// max_right(l,pred)/min_left(r,pred): pred(prod(l,r)) が真になる最大の r または最小の l。O(log(n+1))。
// pred は単位元で真とし、区間を広げて偽になったら真に戻らないものを渡す。max_right<pred>(l)/min_left<pred>(r) も可。
// mapping(f,s,length): 長さ length の区間の集約 s に f を適用。composition(f,g): g の後に f を適用。
// can_skip(f,s,length) は省略可。区間内の各値が変わらない場合に限り true を返せる。添字は 0 始まり。
// S,F はコピー構築可能でムーブ構築・ムーブ代入が非送出。照会は const で履歴を増やさない。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_ROLLBACK_LAZY_SEGMENT_TREE_DEFINED
#define SIRKIT_ROLLBACK_LAZY_SEGMENT_TREE_DEFINED

template <class S, class F, auto op, auto identity, auto mapping, auto composition, auto can_skip = nullptr>
class RollbackLazySegmentTree
{
    struct Node
    {
        S value;
    };
    static_assert(std::is_nothrow_move_constructible_v<Node>);
    static_assert(std::is_nothrow_move_assignable_v<Node>);
    static_assert(std::is_nothrow_move_constructible_v<F>);
    static_assert(std::is_nothrow_move_assignable_v<F>);

    using Index = std::size_t;
    struct Branch
    {
        Index left = 0, right = 0;
    };
    // 履歴中の子は 1 始まりの添字、0 は初期配列側の同じ節点。
    // Change には添字 2 個以上の幅があり、有効な添字の最上位ビットは必ず 0。
    // 左の印は操作の終端を表す。小さな作用なら右の印で作用の有無も表す。
    static constexpr Index kFlag = Index{1} << (std::numeric_limits<Index>::digits - 1);
    struct Change
    {
        Branch child;
        static constexpr bool kCompact = std::is_trivially_default_constructible_v<F> &&
                                         std::is_trivially_copyable_v<F> && sizeof(F) <= 2 * sizeof(Index);
        using Storage = std::conditional_t<kCompact, F, std::optional<F>>;
        S value;
        Storage tag;
        static Storage Store(std::optional<F> &&action) noexcept
        {
            if constexpr (kCompact)
            {
                return action ? std::move(*action) : F();
            }
            else
            {
                return std::move(action);
            }
        }
        template <class Record>
        static auto Action(Record &record) noexcept
        {
            if constexpr (kCompact)
            {
                return record.child.right & kFlag ? std::addressof(record.tag) : nullptr;
            }
            else
            {
                return record.tag ? std::addressof(*record.tag) : nullptr;
            }
        }
        template <typename Make>
        Change(Branch ch, Make make, std::optional<F> action = {})
            : child{ch.left, ch.right | (kCompact && action ? kFlag : 0)}, value(make()),
              tag(Store(std::move(action)))
        {
        }
    };

public:
    using Snapshot = std::size_t;

    explicit RollbackLazySegmentTree(std::size_t n = 0)
        : n_(n), nodes_(Allocate(n)), tags_(n == 0 ? 0 : n - 1), span_(std::bit_ceil(n))
    {
    }

    explicit RollbackLazySegmentTree(std::span<const S> values) : n_(values.size()), span_(0)
    {
        CheckSize(n_);
        span_ = std::bit_ceil(n_);
        if (n_ != 0)
        {
            Build(values);
            tags_.resize(n_ - 1);
        }
    }

    RollbackLazySegmentTree(const RollbackLazySegmentTree &) = default;
    RollbackLazySegmentTree &operator=(const RollbackLazySegmentTree &other)
    {
        RollbackLazySegmentTree copy(other);
        Swap(copy);
        return *this;
    }

    RollbackLazySegmentTree(RollbackLazySegmentTree &&other) noexcept
        : n_(std::exchange(other.n_, 0)), nodes_(std::move(other.nodes_)), tags_(std::move(other.tags_)),
          history_(std::move(other.history_)), committed_(other.committed_), span_(other.span_)
    {
        other.history_.clear();
    }

    RollbackLazySegmentTree &operator=(RollbackLazySegmentTree &&other) noexcept
    {
        RollbackLazySegmentTree moved(std::move(other));
        Swap(moved);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return n_;
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return n_ == 0;
    }

    [[nodiscard]] Snapshot snapshot() const noexcept
    {
        return history_.size();
    }

    void rollback(Snapshot mark)
    {
        if (mark > history_.size() || (mark != 0 && !(history_[mark - 1].child.left & kFlag)))
        {
            throw std::out_of_range("RollbackLazySegmentTree: snapshot");
        }
        Undo(mark);
    }

    void clear_history() noexcept
    {
        if (!history_.empty())
        {
            Commit(0, history_.size());
            committed_ = true;
            history_.clear();
        }
    }

    void apply(std::size_t index, const F &action)
    {
        CheckIndex(index);
        apply(index, index + 1, action);
    }

    void apply(std::size_t left, std::size_t right, const F &action)
    {
        CheckRange(left, right);
        if (left == right)
        {
            return;
        }
        // 根で省略できれば、履歴の拡張も区間の分割も要らない。
        if (CanSkip(action, Read(0, snapshot()), n_))
        {
            return;
        }
        Reserve();
        const auto mark = snapshot();
        try
        {
            Index root;
            if (right - left == n_)
            {
                root = Whole<false>(0, mark, n_, action);
            }
            else if ((kHasSkip || right - left == 1) && !committed_ && !Tag(0, mark))
            {
                // 点更新と、祖先で省略できる区間更新では、最初に片側だけをたどる。
                root = ChangePath<false>(left, right, mark, action);
            }
            else
            {
                root = Apply<false>(0, 0, n_, mark, left, right, action, nullptr);
            }
            if (root != mark)
            {
                history_.back().child.left |= kFlag;
            }
        }
        catch (...)
        {
            Undo(mark);
            throw;
        }
    }

    void set(std::size_t index, const S &value)
    {
        CheckIndex(index);
        if constexpr (sizeof(S) >= 64)
        {
            PrefetchPath(index);
        }
        Reserve();
        const auto mark = snapshot();
        try
        {
            if (n_ > 1 && !committed_ && !Tag(0, mark))
            {
                ChangePath<true>(index, index + 1, mark, value);
            }
            else
            {
                Set(0, 0, n_, mark, index, value, nullptr);
            }
            history_.back().child.left |= kFlag;
        }
        catch (...)
        {
            Undo(mark);
            throw;
        }
    }

    [[nodiscard]] S all_prod() const
    {
        return n_ == 0 ? Identity() : Read(0, history_.size());
    }

    [[nodiscard]] S prod(std::size_t left, std::size_t right) const
    {
        CheckRange(left, right);
        if (left == right)
        {
            return Identity();
        }
        if (right - left == 1)
        {
            return Point(left);
        }
        return Product(0, 0, n_, history_.size(), left, right, nullptr);
    }

    [[nodiscard]] S get(std::size_t index) const
    {
        CheckIndex(index);
        return Point(index);
    }

    template <class Pred>
    [[nodiscard]] std::size_t max_right(std::size_t left, Pred &&pred) const
    {
        return Boundary<false>(left, pred);
    }
    template <auto Pred>
    [[nodiscard]] std::size_t max_right(std::size_t left) const
    {
        return max_right(left, Pred);
    }
    template <class Pred>
    [[nodiscard]] std::size_t min_left(std::size_t right, Pred &&pred) const
    {
        return Boundary<true>(right, pred);
    }
    template <auto Pred>
    [[nodiscard]] std::size_t min_left(std::size_t right) const
    {
        return min_left(right, Pred);
    }

private:
    std::size_t n_;
    std::vector<Node> nodes_;
    // 保留する作用は内部節点だけが持つ。初期列の値は葉も含めて隙間なく並べる。
    std::vector<std::optional<F>> tags_;
    std::vector<Change> history_;
    bool committed_ = false;
    Index span_;

    static void CheckSize(Index n)
    {
        if (n > std::min(std::vector<Node>().max_size() / 2, std::numeric_limits<Index>::max() / 4))
        {
            throw std::length_error("RollbackLazySegmentTree: too many elements");
        }
    }
    static S Identity()
    {
        return std::invoke(identity);
    }
    static std::vector<Node> Allocate(std::size_t n)
    {
        CheckSize(n);
        return n == 0 ? std::vector<Node>{} : std::vector<Node>(2 * n - 1, Node{Identity()});
    }

    void Swap(RollbackLazySegmentTree &other) noexcept
    {
        std::swap(n_, other.n_);
        nodes_.swap(other.nodes_);
        tags_.swap(other.tags_);
        history_.swap(other.history_);
        std::swap(committed_, other.committed_);
        std::swap(span_, other.span_);
    }

    void CheckIndex([[maybe_unused]] std::size_t index) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (index >= n_)
        {
            throw std::out_of_range("RollbackLazySegmentTree: index");
        }
#endif
    }

    void CheckRange([[maybe_unused]] std::size_t left, [[maybe_unused]] std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > n_)
        {
            throw std::out_of_range("RollbackLazySegmentTree: range");
        }
#endif
    }

    // 最下段は左詰め。左部分木の葉はその段が埋まるまで 1 個ずつ増える。
    static Index Mid(Index l, Index r)
    {
        auto k = std::bit_floor(r - l);
        return l + std::min(k, r - l - k / 2);
    }
    // 浅い葉は 2 枠と数え、全境界を最下段の 1 始まりの位置で表す。
    Index Anchor(Index pos) const
    {
        auto p = span_ + pos;
        return p < 2 * n_ ? p : 2 * (p - n_);
    }
    Index Leaf(Index i) const
    {
        auto p = span_ + i;
        return p < 2 * n_ ? p - 1 : p - 1 - n_;
    }
    static Branch BaseChild(Index node)
    {
        return {2 * node + 1, 2 * node + 2};
    }

    // 完全二分木を末尾の節点から順に格納し、葉と内部節点を各 1 回だけ構築する。
    const Node &Base(Index i) const
    {
        return nodes_[2 * n_ - 2 - i];
    }
    void Build(std::span<const S> src)
    {
        nodes_.reserve(2 * n_ - 1);
        auto cut = 2 * n_ - span_;
        for (Index j = cut; j-- > 0;)
        {
            nodes_.emplace_back(src[j]);
        }
        for (Index j = n_; j-- > cut;)
        {
            nodes_.emplace_back(src[j]);
        }
        for (Index i = n_ - 1; i-- > 0;)
        {
            nodes_.emplace_back(std::invoke(op, Base(2 * i + 1).value, Base(2 * i + 2).value));
        }
    }

    [[nodiscard]] const S &Read(Index node, Index id) const noexcept
    {
        return id == 0 ? Base(node).value : history_[id - 1].value;
    }
    const F *Tag(Index node, Index id) const noexcept
    {
        if (id)
        {
            return Change::Action(history_[id - 1]);
        }
        if (!committed_)
        {
            return nullptr;
        }
        const auto &x = tags_[node];
        return x ? std::addressof(*x) : nullptr;
    }
    [[nodiscard]] Branch Children(Index id) const noexcept
    {
        if (id == 0)
        {
            return {};
        }
        auto c = history_[id - 1].child;
        c.left &= ~kFlag;
        if constexpr (Change::kCompact)
        {
            c.right &= ~kFlag;
        }
        return c;
    }

    void Reserve()
    {
        // 各段で端を含む高々 2 節点の子だけを訪れる。途中で履歴が移動しないようにする。
        const Index k = 4 * std::bit_width(n_) + 1;
        if (history_.capacity() - history_.size() < k)
        {
            const auto increment = std::max<Index>(k, snapshot() * 3 / 4);
            history_.reserve(history_.size() + increment);
        }
    }
    // 最新の根から見える節点だけを移す。同じ節点の古い版には触れない。
    void Commit(Index node, Index id) noexcept
    {
        auto &src = history_[id - 1];
        auto &base = nodes_[2 * n_ - 2 - node];
        base.value = std::move(src.value);
        if (node >= tags_.size())
        {
            return;
        }
        if (auto tag = Change::Action(src))
        {
            tags_[node].emplace(std::move(*tag));
        }
        else
        {
            tags_[node].reset();
        }
        auto [a, b] = Children(id);
        if (a)
        {
            Commit(2 * node + 1, a);
        }
        if (b)
        {
            Commit(2 * node + 2, b);
        }
    }
    void Undo(Snapshot mark) noexcept
    {
        history_.erase(history_.begin() + static_cast<std::ptrdiff_t>(mark), history_.end());
    }
    static constexpr bool kHasSkip = !std::is_same_v<decltype(can_skip), std::nullptr_t>;
    static bool CanSkip(const F &action, const S &value, std::size_t length)
    {
        if constexpr (!kHasSkip)
        {
            return false;
        }
        else
        {
            return std::invoke(can_skip, action, value, length);
        }
    }

    // 根と片側の経路では can_skip を先に調べてある。
    template <bool Check = kHasSkip>
    Index Whole(Index node, Index id, Index length, const F &f)
    {
        const auto &prev = Read(node, id);
        if (Check && CanSkip(f, prev, length))
        {
            return id;
        }

        std::optional<F> tag;
        if (length > 1)
        {
            auto old = Tag(node, id);
            if (old)
            {
                tag.emplace(std::invoke(composition, f, *old));
            }
            else
            {
                tag.emplace(f);
            }
        }
        history_.emplace_back(
            Children(id),
            [&]
            {
                return std::invoke(mapping, f, prev, length);
            },
            std::move(tag));
        return history_.size();
    }
    static const F *Pending(const F *newer, const F *older, std::optional<F> &temp)
    {
        if (!older)
        {
            return newer;
        }
        if (!newer)
        {
            return older;
        }
        return std::addressof(temp.emplace(F(std::invoke(composition, *newer, *older))));
    }
    void Prefetch(Index node, Branch child) const
    {
#if defined(__GNUC__) || defined(__clang__)
        __builtin_prefetch(std::addressof(Read(2 * node + 1, child.left)));
        __builtin_prefetch(std::addressof(Read(2 * node + 2, child.right)));
#endif
    }

    // 葉に近い段では初期値のままの節点が多い。端点の経路にある兄弟の初期値を先読みする。
    // 下りる間に読み込めるようにし、余分な読み出しを下の 4 段までに抑える。
    void PrefetchPath(Index index) const
    {
        auto parent = (Leaf(index) + 1) / 2;
        for (int i = 0; i < 4 && parent; ++i, parent /= 2)
        {
            Prefetch(parent - 1, {});
        }
    }

    Index Pull(Index node, Index right, Branch child)
    {
        history_.emplace_back(child,
                              [&]
                              {
                                  return std::invoke(op, Read(node, child.left), Read(right, child.right));
                              });
        return history_.size();
    }

    // 根に保留した作用がなく、初期列側にも作用が残っていない場合の更新。
    // 葉番号のビットで経路をたどる。途中に作用が残っていれば、そこから通常の処理に戻す。
    template <bool Assign>
    Index ChangePath(Index index, Index end, Index root, const std::conditional_t<Assign, S, F> &action)
    {
        const auto leaf = Leaf(index) + 1;
        const Index height = std::bit_width(leaf >> 1);
        std::array<Index, std::numeric_limits<Index>::digits> sibling;
        auto id = root;
        auto depth = height;
        // 浅い葉は最下段の 2 枠を占める。Anchor の逆変換で区間の両端を求める。
        auto boundary = [&](Index side, Index level)
        {
            const auto p = side << (level + (leaf < span_));
            return std::min(p, n_ + p / 2) - span_;
        };
        while (depth)
        {
            const auto node = leaf >> (depth - 1);
            // 省略判定がなければ必ず点更新。区間が左右に分かれたら現在の節点で止まる。
            if (!Assign && kHasSkip && boundary(node + 1, depth - 1) < end)
            {
                break;
            }
            const auto c = Children(id);
            --depth;
            const bool right = node & 1;
            sibling[depth] = right ? c.left : c.right;
            id = right ? c.right : c.left;
            if constexpr (!Assign)
            {
                const auto length = boundary(node + 1, depth) - boundary(node, depth);
                if (CanSkip(action, Read(node - 1, id), length))
                {
                    return root;
                }
            }
            if (id && Change::Action(history_[id - 1]))
            {
                break;
            }
        }
        const auto v = leaf >> depth;
        Index next;
        if constexpr (Assign)
        {
            next = depth == 0 ? LeafValue(action)
                              : Set(v - 1, boundary(v, depth), boundary(v + 1, depth), id, index, action, nullptr);
        }
        else
        {
            next = depth == 0 ? Whole<false>(v - 1, id, 1, action)
                              : Apply<false>(v - 1, boundary(v, depth), boundary(v + 1, depth), id,
                                             index, end, action, nullptr);
            if (next == id)
            {
                return root;
            }
        }
        // 下りながら記録した兄弟と結合し、通常の更新と同じ順で親を履歴へ積む。
        for (Index i = depth; i < height; ++i)
        {
            const auto node = leaf >> i;
            const auto other = sibling[i];
            const auto left = (node & ~Index{1}) - 1;
            next = Pull(left, left + 1, node & 1 ? Branch{other, next} : Branch{next, other});
        }
        return next;
    }

    // 変更した子を先に保存する。根を最後に追加するので、履歴を切るだけで元の版に戻る。
    template <bool Check = kHasSkip>
    Index Apply(Index node, Index begin, Index end, Index id, Index left, Index right, const F &f,
                const F *pending)
    {
        const auto length = end - begin;
        if (left <= begin && end <= right)
        {
            if (pending)
            {
                return Whole(node, id, length, std::invoke(composition, f, *pending));
            }
            return Whole<Check>(node, id, length, f);
        }
        if (Check && !pending && CanSkip(f, Read(node, id), length))
        {
            return id;
        }
        const auto mid = Mid(begin, end);
        const auto [a, b] = BaseChild(node);
        std::optional<F> tmp;
        const auto tag = Pending(pending, Tag(node, id), tmp);
        const auto old = Children(id);
        auto child = old;
        if constexpr (sizeof(S) >= 64)
        {
            // 最初の保留作用から先は子へ作用を伝える。途中で省略できる経路では読み込まない。
            if (tag && !pending)
            {
                if (begin < left)
                {
                    PrefetchPath(left);
                }
                if (right < end && right - left > 1)
                {
                    PrefetchPath(right - 1);
                }
            }
        }
        Prefetch(node, child);
        if (left < mid)
        {
            child.left = Apply(a, begin, mid, child.left, left, right, f, tag);
        }
        else if (tag)
        {
            child.left = Whole(a, child.left, mid - begin, *tag);
        }
        if (right > mid)
        {
            child.right = Apply(b, mid, end, child.right, left, right, f, tag);
        }
        else if (tag)
        {
            child.right = Whole(b, child.right, end - mid, *tag);
        }
        if (!tag && child.left == old.left && child.right == old.right)
        {
            return id;
        }
        return Pull(a, b, child);
    }

    Index LeafValue(const S &value)
    {
        history_.emplace_back(Branch{},
                              [&]
                              {
                                  return value;
                              });
        return history_.size();
    }

    Index Set(Index node, Index begin, Index end, Index id, Index index, const S &value, const F *pending)
    {
        if (end - begin == 1)
        {
            return LeafValue(value);
        }
        const auto mid = Mid(begin, end);
        const auto [a, b] = BaseChild(node);
        std::optional<F> tmp;
        const auto tag = Pending(pending, Tag(node, id), tmp);
        auto child = Children(id);
        Prefetch(node, child);
        if (index < mid)
        {
            child.left = Set(a, begin, mid, child.left, index, value, tag);
            if (tag)
            {
                child.right = Whole(b, child.right, end - mid, *tag);
            }
        }
        else
        {
            if (tag)
            {
                child.left = Whole(a, child.left, mid - begin, *tag);
            }
            child.right = Set(b, mid, end, child.right, index, value, tag);
        }
        return Pull(a, b, child);
    }

    S Point(Index i) const
    {
        Index id = history_.size(), v = Leaf(i) + 1;
        std::optional<F> acc;
        for (auto h = std::bit_width(v) - 1; h && (id || committed_); --h)
        {
            auto cur = Tag((v >> h) - 1, id);
            if (cur)
            {
                if (acc)
                {
                    acc = F(std::invoke(composition, *acc, *cur));
                }
                else
                {
                    acc.emplace(*cur);
                }
            }
            auto c = Children(id);
            id = ((v >> (h - 1)) & 1) ? c.right : c.left;
        }
        const auto &value = Read(v - 1, id);
        if (acc)
        {
            return std::invoke(mapping, *acc, value, Index{1});
        }
        return value;
    }

    // 初期配列には未反映の作用がない。境界の最下位の 1 から隣の完全な区間を拾う。
    template <bool Prefix>
    S Plain(Index node, Index l, Index r, Index p) const
    {
        if (p == (Prefix ? r : l))
        {
            return Base(node).value;
        }
        auto x = Anchor(p), y = Anchor(Prefix ? l : r);
        auto next = [&]() -> const S &
        {
            const auto i = x >> std::countr_zero(x);
            if constexpr (Prefix)
            {
                x &= x - 1;
                return Base(i - 2).value;
            }
            else
            {
                x += x & -x;
                return Base(i - 1).value;
            }
        };
        // op and mapping may return const S&. Construct the result before
        // assignment because only move assignment is required of S.
        S value(next());
        while (x != y)
        {
            if constexpr (Prefix)
            {
                value = S(std::invoke(op, next(), std::move(value)));
            }
            else
            {
                value = S(std::invoke(op, std::move(value), next()));
            }
        }
        return value;
    }
    // 履歴を消した後は親の作用も調べる。兄弟と結合してから親の作用を適用する。
    template <bool Prefix>
    S Materialized(Index node, Index p) const
    {
        const auto x = Anchor(p);
        auto height = std::countr_zero(x);
        auto i = (x >> height) - static_cast<Index>(Prefix);
        S value(Base(i - 1).value);
        while (i != node + 1)
        {
            if ((i & 1) == static_cast<Index>(Prefix))
            {
                if constexpr (Prefix)
                {
                    value = S(std::invoke(op, Base(i - 2).value, std::move(value)));
                }
                else
                {
                    value = S(std::invoke(op, std::move(value), Base(i).value));
                }
            }
            i >>= 1;
            ++height;
            const auto &f = tags_[i - 1];
            if (f)
            {
                const auto side = (i + static_cast<Index>(!Prefix)) << height;
                const auto pos = std::min(side, n_ + side / 2) - span_;
                value = S(std::invoke(mapping, *f, std::move(value), Prefix ? p - pos : pos - p));
            }
        }
        return value;
    }
    S Full(Index node, Index id, Index length, const F *pending) const
    {
        const auto &v = Read(node, id);
        if (pending)
        {
            return std::invoke(mapping, *pending, v, length);
        }
        return v;
    }
    // 履歴がある間は上から、初期配列側に戻ったら下から境界をたどる。
    template <bool Prefix>
    S Side(Index node, Index l, Index r, Index id, Index p, const F *pending) const
    {
        if (!id)
        {
            auto v = committed_ && p != (Prefix ? r : l) ? Materialized<Prefix>(node, p)
                                                         : Plain<Prefix>(node, l, r, p);
            if (pending)
            {
                return std::invoke(mapping, *pending, std::move(v), Prefix ? p - l : r - p);
            }
            return v;
        }
        S result = Identity();
        auto fold = [&](S val)
        {
            if constexpr (Prefix)
            {
                result = S(std::invoke(op, std::move(result), std::move(val)));
            }
            else
            {
                result = S(std::invoke(op, std::move(val), std::move(result)));
            }
        };
        std::optional<F> temp;
        while (id && p != (Prefix ? r : l))
        {
            auto m = Mid(l, r);
            auto c = Children(id);
            pending = Pending(pending, Tag(node, id), temp);
            node = 2 * node + 1;
            if (Prefix ? p <= m : p < m)
            {
                if constexpr (!Prefix)
                {
                    fold(Full(node + 1, c.right, r - m, pending));
                }
                r = m;
                id = c.left;
            }
            else
            {
                if constexpr (Prefix)
                {
                    fold(Full(node, c.left, m - l, pending));
                }
                l = m;
                ++node;
                id = c.right;
            }
        }
        if (p == (Prefix ? r : l))
        {
            fold(Full(node, id, r - l, pending));
        }
        else
        {
            auto v = committed_ ? Materialized<Prefix>(node, p) : Plain<Prefix>(node, l, r, p);
            if (pending)
            {
                v = S(std::invoke(mapping, *pending, std::move(v), Prefix ? p - l : r - p));
            }
            fold(std::move(v));
        }
        return result;
    }
    S Product(Index node, Index begin, Index end, Index id, Index left, Index right, const F *pending) const
    {
        if (left == begin && right == end)
        {
            return Full(node, id, end - begin, pending);
        }
        auto mid = Mid(begin, end);
        auto child = Children(id);
        auto [a, b] = BaseChild(node);
        std::optional<F> tmp;
        auto tag = Pending(pending, Tag(node, id), tmp);
        if (right <= mid)
        {
            return Product(a, begin, mid, child.left, left, right, tag);
        }
        if (left >= mid)
        {
            return Product(b, mid, end, child.right, left, right, tag);
        }
        return std::invoke(op, Side<false>(a, begin, mid, child.left, left, tag),
                           Side<true>(b, mid, end, child.right, right, tag));
    }

    template <bool Reverse, class Pred>
    Index Boundary(Index pos, Pred &pred) const
    {
        CheckRange(pos, pos);
        S sum = Identity();
#ifndef SKIP_RUNTIME_CHECKS
        if (!std::invoke(pred, std::as_const(sum)))
        {
            throw std::invalid_argument("RollbackLazySegmentTree: predicate rejects identity");
        }
#endif
        if (pos == (Reverse ? 0 : n_))
        {
            return pos;
        }
        return Search<Reverse>(0, 0, n_, snapshot(), pos, pred, sum, nullptr);
    }

    // 完全に含まれる節点を順に加える。初めて条件を破る節点だけを葉まで下りる。
    template <bool Reverse, class Pred>
    Index Search(Index node, Index begin, Index end, Index id, Index pos, Pred &pred, S &sum,
                 const F *pending) const
    {
        const auto limit = Reverse ? Index{0} : n_;
        if (Reverse ? end <= pos : pos <= begin)
        {
            auto block = Full(node, id, end - begin, pending);
            S joined = Reverse ? std::invoke(op, std::move(block), std::as_const(sum))
                               : std::invoke(op, std::as_const(sum), std::move(block));
            if (std::invoke(pred, std::as_const(joined)))
            {
                sum = std::move(joined);
                return limit;
            }
            if (end - begin == 1)
            {
                return Reverse ? end : begin;
            }
        }
        auto mid = Mid(begin, end);
        auto [a, b] = BaseChild(node);
        auto child = Children(id);
        std::optional<F> temp;
        auto tag = Pending(pending, Tag(node, id), temp);
        auto left = [&]
        {
            return Search<Reverse>(a, begin, mid, child.left, pos, pred, sum, tag);
        };
        auto right = [&]
        {
            return Search<Reverse>(b, mid, end, child.right, pos, pred, sum, tag);
        };
        if (Reverse ? pos > mid : pos < mid)
        {
            auto bound = Reverse ? right() : left();
            if (bound != limit)
            {
                return bound;
            }
        }
        return Reverse ? left() : right();
    }
};
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
