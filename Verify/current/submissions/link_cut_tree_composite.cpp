#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 2828e00652a7073613f593c6df08ef54a6cfc3b5a0cd50054a569b8d3b7856f6
// Verify: https://judge.yosupo.jp/problem/dynamic_tree_vertex_set_path_composite
// Submission: https://judge.yosupo.jp/submission/428579

// Library: DataStructure/Link_Cut_Tree.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（スプレー木による動的木）: https://www.cs.cmu.edu/~sleator/papers/Self-Adjusting.htm
// 参考（補助木の親と経路の親を符号で区別）: https://judge.yosupo.jp/submission/419210
// 参考（数学的構成・機能）: https://nyaannyaan.github.io/library/lct/link-cut-base.hpp
// 参考（数学的構成・機能）: https://ei1333.github.io/library/structure/dynamic-tree/lazy-link-cut-tree.hpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/link_cut_tree.md
//
// API一覧
// [LinkCutTree<T=int64_t, Op=plus<T>, Action=内部の作用なし型, Mapping=内部既定型, Composition=内部既定型, Commutative=false>]
// LinkCutTree(values={}, identity=T{}, op=Op{}, mapping=Mapping{}, composition=Composition{}): vector/spanの各値を持つ孤立頂点を構築。O(n+1)時間・領域。
// from_parents(values,parents,identity=T{},op=Op{},mapping=Mapping{},composition=Composition{}): 親列から森を線形時間で構築。根は-1。
// 親列の長さ・添字・閉路を検査する。時間・追加領域はO(n+1)。
// Tはcopyable、Opはconst呼出可能な結合演算、identityは左右の単位元。非可換でも可。演算・コピー等をO(1)とする。
// Opの戻り値はTに暗黙変換できること。非可換のOpにpath_aggregateがあれば順・逆の積をまとめて求める。
// 可換なOpにはCommutative=trueで逆順の集約を省ける。整数のstd::plus<T>では自動で省く。
// 作用を使う場合はAction/Mapping/Compositionを指定。mapping(f,積,頂点数)、composition(new,old)はnewを後に作用。
// 作用は全頂点へ同じように適用でき、積に分配し、反転と可換であること。値・演算の数値範囲も利用者の前提。
// 値操作・演算・作用等から同じ木へ再入しない。
// 頂点は0..size()-1。n<=INT_MAX。以下の森操作は償却O(log(n+1))、1回は最悪O(n+1)。再帰しない。
// link(u,v): 別成分なら辺を加えてtrue、閉路/自己辺ならfalse。cut(u,v): その辺があれば除いてtrue、なければfalse。
// connected(u,v): 同じ成分か。make_root(v): vを成分の根にする。find_root(v): 現在の根の頂点番号。
// get(v)/set(v,x)/transform(v,fn): 値をコピー/代入/fn(旧値)で更新。fnから同じ木へ再入しない。
// path_prod(u,v): uからvへ端点を含め順に合成したoptional<T>。未接続ならnullopt。
// path_size(u,v): パスの頂点数、未接続なら0。path_length(u,v): 辺数のoptional、未接続ならnullopt。
// kth_on_path(u,v,k): u側から0始まりk番目の頂点。未接続/順位範囲外ならnullopt。
// apply(v,f)/apply(u,v,f): 点/パス作用。作用あり型だけ。パス版は未接続なら変更せずfalse、成功true。
// lca(root,u,v): rootを根にしたLCA。3頂点が同じ成分でなければnullopt。
// パス操作・link/cutは根の向きを変える場合がある。根が重要ならmake_root/lcaで明示する。
// size()/empty()/usable(): 頂点数/空か/例外後も森操作できるか。O(1)。reset(values): 同じ演算で孤立頂点へ再構築、O(旧n+n+1)。
// clear(): 空へ戻して頂点領域を解放、O(n+1)。swap(other): O(1)。コピーは頂点/辺/遅延の領域が独立、演算設定はconst共有。
// コピー/再構築の確保・コピー失敗時は元を保つ。moveはO(1)・noexcept、移動元は同じ設定の空の森として再利用できる。
// 森操作中に値操作/演算/作用が例外を送出したらusable()==false。以後はreset/clear/代入等で復旧するまで森操作不可。
// 値/Actionの失敗後も安全に破棄できること。外部状態は巻き戻さない。値/Actionはcopyable、設定はmove_constructibleで破棄はnoexcept。
// 添字検査だけをSKIP_RUNTIME_CHECKSで除く。容量・添字表現の上限、接続/辺/順位の戻り値、例外後の無効化は常に維持。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <algorithm>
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
#ifndef SIRKIT_LINK_CUT_TREE_SUPPORT_DEFINED
#define SIRKIT_LINK_CUT_TREE_SUPPORT_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
struct NoLinkCutAction {};
template<class T> struct NoLinkCutMapping {
    T operator()(NoLinkCutAction, const T& value, std::size_t) const { return value; }
};
struct NoLinkCutComposition {
    NoLinkCutAction operator()(NoLinkCutAction, NoLinkCutAction) const noexcept { return {}; }
};
template<class Action, bool Enabled> struct LinkCutLazyState { std::optional<Action> pending; };
template<class Action> struct LinkCutLazyState<Action, false> {};
inline void CheckLinkCutCapacity(std::size_t n, std::size_t nodes) {
    const auto int_limit = static_cast<std::size_t>(std::numeric_limits<int>::max());
    if (n >= nodes || n > int_limit) throw std::length_error("LinkCutTree: capacity");
}
}
#endif

#ifndef SIRKIT_LINK_CUT_TREE_DEFINED
#define SIRKIT_LINK_CUT_TREE_DEFINED
template<class T = std::int64_t, class Op = std::plus<T>,
         class Action = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::NoLinkCutAction,
         class Mapping = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::NoLinkCutMapping<T>,
         class Composition = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::NoLinkCutComposition,
         bool Commutative = false>
class LinkCutTree {
    static constexpr bool has_action = !std::is_same_v<Action, /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::NoLinkCutAction>;
    static_assert(std::copyable<T>);
    static_assert(has_action || (std::is_same_v<Mapping, /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::NoLinkCutMapping<T>> && std::is_same_v<Composition, /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::NoLinkCutComposition>), "LinkCutTree: specify Action with Mapping/Composition");
    static_assert(std::move_constructible<Op> && std::move_constructible<Mapping> && std::move_constructible<Composition>);
    static_assert(std::is_invocable_r_v<T, const Op&, const T&, const T&>);
    static_assert(!has_action || std::copyable<Action>);
    static_assert(!has_action || std::is_invocable_r_v<T, const Mapping&, const Action&, const T&, std::size_t>);
    static_assert(!has_action || std::is_invocable_r_v<Action, const Composition&, const Action&, const Action&>);
    struct Config {
        T identity;
        [[no_unique_address]] Op op;
        [[no_unique_address]] Mapping mapping;
        [[no_unique_address]] Composition composition;
        Config(const T& id, Op operation, Mapping map, Composition compose)
            : identity(id), op(std::move(operation)), mapping(std::move(map)), composition(std::move(compose)) {}
    };
    static constexpr bool builtin_sum = std::is_integral_v<T> && std::is_same_v<Op, std::plus<T>>;
    static constexpr bool commutative = Commutative || builtin_sum;
    struct NoBackward {
        explicit NoBackward(const T&) noexcept {}
    };
    struct Node {
        // Positive for an auxiliary-tree edge. Negative for the
        // represented-tree parent of the first vertex on this path.
        int parent = 0, child[2]{0, 0};
        static constexpr std::uint32_t kReverse = std::uint32_t{1} << 31;
        static constexpr std::uint32_t kCount = kReverse - 1;
        std::uint32_t count_and_reverse;
        T value, forward;
        [[no_unique_address]] std::conditional_t<commutative, NoBackward, T> backward;
        const T& reverse_value() const {
            if constexpr (commutative) return forward;
            else return backward;
        }
        [[no_unique_address]] /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::LinkCutLazyState<Action, has_action> lazy;
        std::size_t count() const noexcept { return count_and_reverse & kCount; }
        bool reversed() const noexcept { return (count_and_reverse & kReverse) != 0; }
        void set_count(std::size_t n) noexcept {
            count_and_reverse = (count_and_reverse & kReverse) | static_cast<std::uint32_t>(n);
        }
        void flip() noexcept { count_and_reverse ^= kReverse; }
        explicit Node(const T& input, std::uint32_t length = 1)
            : count_and_reverse(length), value(input), forward(input), backward(input) {}
    };
    // 親子は非所有の配列添字。設定と頂点配列が所有する。
    std::shared_ptr<const Config> config_;
    std::vector<Node> nodes_;
    std::size_t size_ = 0;
    bool failed_ = false;

    void reserve_nodes(std::size_t n) {
        detail::CheckLinkCutCapacity(n, nodes_.max_size());
        nodes_.reserve(n + 1);
        nodes_.emplace_back(config_->identity, 0);
        size_ = n;
    }
    template<class Values> void initialize(const Values& values) {
        reserve_nodes(values.size());
        for (std::size_t i = 0; i < size_; ++i) nodes_.emplace_back(values[i]);
    }
    // reset 用の構築を、単位元に 0 を指定した公開コンストラクタと区別する。
    struct ReuseConfig {};
    template<class Values> LinkCutTree(ReuseConfig, const Values& values, std::shared_ptr<const Config> config)
        : config_(std::move(config)) { initialize(values); }
    LinkCutTree(std::shared_ptr<const Config> config, std::span<const T> values, std::span<const int> parents)
        : config_(std::move(config)) {
        reserve_nodes(values.size());
        const int n = static_cast<int>(size_);
        bool smaller = true, larger = true;
        for (int child = 0; child < n; ++child) {
            const int p = parents[child];
            if (p < -1 || p >= n) throw std::out_of_range("LinkCutTree: parent");
            smaller &= p < child;
            larger &= p == -1 || p > child;
            nodes_.emplace_back(values[child]).parent = -(p + 1);
        }
        // 各辺を子から親へたどるとき、番号が必ず増えるか、必ず減るなら閉路はない。
        if (smaller || larger) return;
        // 検査中の鎖に戻れば閉路。以前に検査した鎖に合流したらそこで終える。
        std::vector<std::uint8_t> visited(n);
        for (int child = 0; child < n; ++child) {
            int current = child;
            while (current >= 0 && visited[current] == 0) {
                visited[current] = 1;
                current = parents[current];
            }
            if (current >= 0 && visited[current] == 1) throw std::invalid_argument("LinkCutTree: parent cycle");
            for (current = child; current >= 0 && visited[current] == 1; current = parents[current]) {
                visited[current] = 2;
            }
        }
    }
    void check_vertex(int vertex) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (vertex < 0 || static_cast<std::size_t>(vertex) >= size_) throw std::out_of_range("LinkCutTree: vertex");
#else
        (void)vertex;
#endif
    }
    template<class Fn> decltype(auto) operate(Fn&& operation) {
        if (failed_) throw std::logic_error("LinkCutTree: reset required after exception");
        try { return std::forward<Fn>(operation)(); }
        catch (...) { failed_ = true; throw; }
    }
    // 単独の値と演算結果を条件演算子で選ぶ前に、戻り値を T にそろえる。
    T combine(const T& first, const T& last) const {
        return std::invoke(config_->op, first, last);
    }
    void pull(int vertex) {
        auto& node = nodes_[vertex];
        const int left = node.child[0], right = node.child[1];
        node.set_count(nodes_[left].count() + 1 + nodes_[right].count());
        if constexpr (builtin_sum) {
            node.forward = nodes_[left].forward + node.value + nodes_[right].forward;
        } else if constexpr (commutative) {
            const T part = combine(nodes_[left].forward, node.value);
            node.forward = combine(part, nodes_[right].forward);
        } else if constexpr (requires {
            config_->op.path_aggregate(nodes_[left].forward, nodes_[left].backward, node.value,
                                       nodes_[right].forward, nodes_[right].backward);
        }) {
            auto [forward, backward] = config_->op.path_aggregate(nodes_[left].forward, nodes_[left].backward,
                node.value, nodes_[right].forward, nodes_[right].backward);
            node.forward = std::move(forward);
            node.backward = std::move(backward);
        } else {
            T forward = left == 0 ? node.value : combine(nodes_[left].forward, node.value);
            if (right != 0) forward = combine(forward, nodes_[right].forward);
            T backward = right == 0 ? node.value : combine(nodes_[right].backward, node.value);
            if (left != 0) backward = combine(backward, nodes_[left].backward);
            node.forward = std::move(forward); node.backward = std::move(backward);
        }
    }
    void reverse(int vertex) {
        if (vertex == 0) return;
        auto& node = nodes_[vertex];
        using std::swap;
        swap(node.child[0], node.child[1]);
        if constexpr (!commutative) swap(node.forward, node.backward);
        node.flip();
    }
    // 集約値は先に更新し、各頂点の値には push する時に保留分をまとめて適用する。
    void append_action(Node& node, const Action& action) requires(has_action) {
        if (node.lazy.pending) {
            Action next = std::invoke(config_->composition, action, std::as_const(*node.lazy.pending));
            *node.lazy.pending = std::move(next);
        } else node.lazy.pending.emplace(action);
    }
    void apply_node(int vertex, const Action& action) requires(has_action) {
        if (vertex == 0) return;
        auto& node = nodes_[vertex];
        T forward = std::invoke(config_->mapping, action, std::as_const(node.forward), node.count());
        if constexpr (!commutative) {
            T backward = std::invoke(config_->mapping, action, std::as_const(node.backward), node.count());
            node.backward = std::move(backward);
        }
        node.forward = std::move(forward);
        append_action(node, action);
    }
#if defined(__GNUC__) || defined(__clang__)
    [[gnu::always_inline]]
#endif
    void push(int vertex, int rotating_child = 0) {
        auto& node = nodes_[vertex];
        if (node.reversed()) {
            reverse(node.child[0]); reverse(node.child[1]); node.flip();
        }
        if constexpr (has_action) {
            if (node.lazy.pending) {
                const auto& action = *node.lazy.pending;
                T value = std::invoke(config_->mapping, action, std::as_const(node.value), std::size_t{1});
                node.value = std::move(value);
                if (rotating_child != 0) {
                    // この子は直後に push し、回転で集約値を作り直す。
                    // 今の集約値は使わないので作用だけを渡し、もう一方の子は通常どおり更新する。
                    const int other = node.child[node.child[0] == rotating_child];
                    apply_node(other, action);
                    append_action(nodes_[rotating_child], action);
                } else {
                    apply_node(node.child[0], action);
                    apply_node(node.child[1], action);
                }
                node.lazy.pending.reset();
            }
        }
    }
    void attach_child(int parent, int side, int child) noexcept {
        nodes_[parent].child[side] = child;
        // 頂点0は空の子を表す。0の親は参照しないため同じ書き込みでよい。
        nodes_[child].parent = parent;
    }
    void replace_auxiliary_top(int vertex, int old) noexcept {
        const int above = nodes_[old].parent;
        if (above > 0) nodes_[above].child[nodes_[above].child[1] == old] = vertex;
        nodes_[vertex].parent = above;
    }
    // Rotation changes the shape of this interval while preserving its
    // order, so the new top can inherit the aggregate of the old top.
    void transfer_aggregate(int vertex, int previous) {
        auto &top = nodes_[vertex];
        auto &old = nodes_[previous];
        top.set_count(old.count());
        top.forward = std::move(old.forward);
        if constexpr (!commutative) top.backward = std::move(old.backward);
    }
    // 回転で子が変わる 2～3 頂点だけを上から順に push する。
    // 補助木の根から下る途中ですでに push した経路なら、同じ伝播を繰り返さない。
    template<bool AlreadyPushed = false>
    void splay(int vertex) {
        while (nodes_[vertex].parent > 0) {
            const int parent = nodes_[vertex].parent;
            const int grandparent = nodes_[parent].parent;
            if (grandparent <= 0) {
                if constexpr (!AlreadyPushed) {
                    push(parent, vertex);
                    push(vertex);
                }
                const int side = nodes_[parent].child[1] == vertex;
                transfer_aggregate(vertex, parent);
                replace_auxiliary_top(vertex, parent);
                attach_child(parent, side, nodes_[vertex].child[side ^ 1]);
                attach_child(vertex, side ^ 1, parent);
                pull(parent);
                return;
            }
            if constexpr (!AlreadyPushed) {
                push(grandparent, parent);
                push(parent, vertex);
                push(vertex);
            }
            const int top_side = nodes_[grandparent].child[1] == parent;
            const int side = nodes_[parent].child[1] == vertex;
            transfer_aggregate(vertex, grandparent);
            replace_auxiliary_top(vertex, grandparent);
            // 回転後、元の祖父を子に持つのは同方向なら親、逆方向なら自分。
            const int middle = side == top_side ? parent : vertex;
            attach_child(grandparent, top_side, nodes_[middle].child[top_side ^ 1]);
            attach_child(parent, side, nodes_[vertex].child[side ^ 1]);
            attach_child(middle, top_side ^ 1, grandparent);
            attach_child(vertex, side ^ 1, parent);
            pull(grandparent);
            pull(parent);
        }
        if constexpr (!AlreadyPushed) push(vertex);
    }
    void prefer(int vertex, int branch) {
        const int old = nodes_[vertex].child[1];
        if (old == branch) return;
        if (old != 0) nodes_[old].parent = -vertex;
        attach_child(vertex, 1, branch);
        pull(vertex);
    }
    template <bool SplayLast = true>
    int access(int vertex) {
        int last = 0;
        for (int current = vertex; current != 0; current = -nodes_[current].parent) {
            splay(current);
            prefer(current, last);
            last = current;
        }
        if constexpr (SplayLast) splay(vertex);
        return last;
    }
    void make_root_impl(int vertex) { access(vertex); reverse(vertex); }
    int find_root_impl(int vertex) {
        access(vertex);
        for (;;) { push(vertex); if (nodes_[vertex].child[0] == 0) break; vertex = nodes_[vertex].child[0]; }
        splay<true>(vertex); return vertex;
    }
    // 合流点を補助木の根に置いたまま返す。右部分木が first へ、
    // 経路の親でつながった lower が last へ下る道。別成分なら {0, 0}。
    std::pair<int, int> split_path(int first, int last) {
        const int top = access<false>(first);
        int lower = 0;
        for (int current = last;; current = -nodes_[current].parent) {
            splay(current);
            if (nodes_[current].parent == 0) {
                // 同じ補助木であれば、もとの根 top は current 自身か、
                // 今の splay で current の下へ移った頂点のいずれか。
                if (current != top && nodes_[top].parent == 0) return {0, 0};
                return {current, lower};
            }
            prefer(current, lower);
            lower = current;
        }
    }
public:
    explicit LinkCutTree(std::span<const T> values = {}, const T& identity = T{}, Op op = Op{},
                         Mapping mapping = Mapping{}, Composition composition = Composition{})
        : config_(std::make_shared<Config>(identity, std::move(op), std::move(mapping), std::move(composition))) { initialize(values); }
    [[nodiscard]] static LinkCutTree from_parents(std::span<const T> values, std::span<const int> parents,
                                                   const T& identity = T{}, Op op = Op{},
                                                   Mapping mapping = Mapping{}, Composition composition = Composition{}) {
        if (parents.size() != values.size()) throw std::invalid_argument("LinkCutTree: parent count");
        auto config = std::make_shared<Config>(identity, std::move(op), std::move(mapping), std::move(composition));
        return LinkCutTree(std::move(config), values, parents);
    }
    explicit LinkCutTree(const std::vector<T>& values, const T& identity = T{}, Op op = Op{},
                         Mapping mapping = Mapping{}, Composition composition = Composition{})
        : config_(std::make_shared<Config>(identity, std::move(op), std::move(mapping), std::move(composition))) { initialize(values); }
    LinkCutTree(const LinkCutTree& other)
        : config_(other.config_), nodes_(other.nodes_), size_(other.size_), failed_(other.failed_) {}
    LinkCutTree& operator=(const LinkCutTree& other) {
        if (this != &other) { LinkCutTree replacement(other); swap(replacement); }
        return *this;
    }
    LinkCutTree(LinkCutTree&& other) noexcept
        : config_(other.config_), nodes_(std::move(other.nodes_)),
          size_(std::exchange(other.size_, 0)), failed_(std::exchange(other.failed_, false)) {
        other.nodes_.clear();
    }
    LinkCutTree& operator=(LinkCutTree&& other) noexcept {
        if (this != &other) { LinkCutTree replacement(std::move(other)); swap(replacement); }
        return *this;
    }
    std::size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }
    bool usable() const noexcept { return !failed_; }
    void reset(std::span<const T> values) { LinkCutTree replacement(ReuseConfig{}, values, config_); swap(replacement); }
    void reset(const std::vector<T>& values) { LinkCutTree replacement(ReuseConfig{}, values, config_); swap(replacement); }
    void clear() noexcept {
        std::vector<Node>().swap(nodes_);
        size_ = 0; failed_ = false;
    }
    void swap(LinkCutTree& other) noexcept {
        config_.swap(other.config_); nodes_.swap(other.nodes_);
        std::swap(size_, other.size_); std::swap(failed_, other.failed_);
    }
    friend void swap(LinkCutTree& first, LinkCutTree& second) noexcept { first.swap(second); }
    bool connected(int first, int last) {
        check_vertex(first); check_vertex(last);
        return operate([&] { return first == last || split_path(first + 1, last + 1).first != 0; });
    }
    void make_root(int vertex) { check_vertex(vertex); operate([&] { make_root_impl(vertex + 1); }); }
    int find_root(int vertex) { check_vertex(vertex); return operate([&] { return find_root_impl(vertex + 1) - 1; }); }
    bool link(int first, int last) {
        check_vertex(first); check_vertex(last);
        return operate([&] {
            const int u = first + 1, v = last + 1;
            if (u == v) return false;
            if (nodes_[u].parent != 0 || nodes_[u].child[0] != 0) make_root_impl(u);
            const int top = access<false>(v);
            if (top == u || nodes_[u].parent != 0) return false;
            nodes_[u].parent = -v;
            return true;
        });
    }
    bool cut(int first, int last) {
        check_vertex(first); check_vertex(last);
        return operate([&] {
            const int u = first + 1, v = last + 1;
            if (u == v) return false;
            // A path-parent pointer identifies an actual adjacent edge only
            // when the child is first in its auxiliary path.
            splay(u);
            if (nodes_[u].parent == -v && nodes_[u].child[0] == 0) {
                nodes_[u].parent = 0;
                return true;
            }
            splay(v);
            if (nodes_[v].parent == -u && nodes_[v].child[0] == 0) {
                nodes_[v].parent = 0;
                return true;
            }
            // After splaying u, its successor is leftmost in u's right
            // subtree and its predecessor is rightmost in u's left subtree.
            // Splaying either one puts u beside it with no vertex between.
            if (nodes_[v].child[0] == u && nodes_[u].child[1] == 0) {
                nodes_[u].parent = nodes_[v].parent;
                nodes_[v].parent = nodes_[v].child[0] = 0;
                pull(v);
                return true;
            }
            if (nodes_[v].child[1] == u && nodes_[u].child[0] == 0) {
                nodes_[v].child[1] = nodes_[u].parent = 0;
                pull(v);
                return true;
            }
            return false;
        });
    }
    T get(int vertex) {
        check_vertex(vertex);
        return operate([&] { splay(vertex + 1); return nodes_[vertex + 1].value; });
    }
    void set(int vertex, const T& value) {
        check_vertex(vertex);
        operate([&] { const int u = vertex + 1; splay(u); nodes_[u].value = value; pull(u); });
    }
    template<class Fn> void transform(int vertex, Fn&& function) {
        check_vertex(vertex);
        operate([&] {
            const int u = vertex + 1; splay(u);
            nodes_[u].value = std::invoke(std::forward<Fn>(function), std::as_const(nodes_[u].value)); pull(u);
        });
    }
    std::optional<T> path_prod(int first, int last) {
        check_vertex(first); check_vertex(last);
        return operate([&]() -> std::optional<T> {
            const int u = first + 1, v = last + 1;
            if (u == v) { splay(u); return nodes_[u].value; }
            const auto [middle, lower] = split_path(u, v);
            if (middle == 0) return std::nullopt;
            const auto& node = nodes_[middle];
            const int toward_first = node.child[1];
            T result = toward_first == 0 ? node.value :
                combine(nodes_[toward_first].reverse_value(), node.value);
            if (lower != 0) result = combine(result, nodes_[lower].forward);
            return result;
        });
    }
    std::size_t path_size(int first, int last) {
        check_vertex(first); check_vertex(last);
        return operate([&]() -> std::size_t {
            if (first == last) return 1;
            const auto [middle, lower] = split_path(first + 1, last + 1);
            if (middle == 0) return 0;
            return nodes_[nodes_[middle].child[1]].count() + 1 + nodes_[lower].count();
        });
    }
    std::optional<std::size_t> path_length(int first, int last) {
        const auto count = path_size(first, last);
        return count == 0 ? std::nullopt : std::optional<std::size_t>(count - 1);
    }
    std::optional<int> kth_on_path(int first, int last, std::size_t k) {
        check_vertex(first); check_vertex(last);
        return operate([&]() -> std::optional<int> {
            if (first == last) return k == 0 ? std::optional<int>(first) : std::nullopt;
            if (k >= size_) return std::nullopt;
            const auto [middle, lower] = split_path(first + 1, last + 1);
            if (middle == 0) return std::nullopt;
            const int upper = nodes_[middle].child[1];
            const auto before = nodes_[upper].count();
            if (k == before) return middle - 1;
            // first 側では後ろから、last 側では前から数える。
            const int side = k < before;
            int current = side ? upper : lower;
            if (!side) {
                k -= before + 1;
                if (k >= nodes_[lower].count()) return std::nullopt;
            }
            for (;;) {
                push(current);
                const auto count = nodes_[nodes_[current].child[side]].count();
                if (k < count) current = nodes_[current].child[side];
                else if (k == count) { splay<true>(current); return current - 1; }
                else { k -= count + 1; current = nodes_[current].child[side ^ 1]; }
            }
        });
    }
    void apply(int vertex, const Action& action) requires(has_action) {
        transform(vertex, [&](const T& value) -> T { return std::invoke(config_->mapping, action, value, std::size_t{1}); });
    }
    bool apply(int first, int last, const Action& action) requires(has_action) {
        if (first == last) {
            apply(first, action);
            return true;
        }
        check_vertex(first); check_vertex(last);
        return operate([&] {
            const auto [middle, lower] = split_path(first + 1, last + 1);
            if (middle == 0) return false;
            auto& node = nodes_[middle];
            apply_node(node.child[1], action);
            apply_node(lower, action);
            T updated = std::invoke(config_->mapping, action, std::as_const(node.value), std::size_t{1});
            node.value = std::move(updated);
            pull(middle);
            return true;
        });
    }
    std::optional<int> lca(int root, int first, int last) {
        check_vertex(root); check_vertex(first); check_vertex(last);
        return operate([&]() -> std::optional<int> {
            const int r = root + 1, u = first + 1, v = last + 1;
            make_root_impl(r);
            // 連結なら、r は合流点自身か合流点の補助木内にある。
            const int middle = split_path(u, v).first;
            if (middle == 0 || (middle != r && nodes_[r].parent == 0)) return std::nullopt;
            return middle - 1;
        });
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

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
struct Affine
{
    std::uint32_t a, b;
};

struct Compose
{
    static constexpr std::uint64_t mod = 998244353;

    Affine operator()(Affine first, Affine second) const noexcept
    {
        return {
            static_cast<std::uint32_t>(std::uint64_t{first.a} * second.a % mod),
            static_cast<std::uint32_t>((std::uint64_t{first.b} * second.a + second.b) % mod)
        };
    }
};

class Input
{
#ifdef SKIP_RUNTIME_CHECKS
    VerifyUnsignedBlockInput input_;
    std::array<std::uint32_t, 512> buffer_{};
    std::size_t next_ = buffer_.size();
#endif

public:
    std::uint32_t operator()()
    {
#ifdef SKIP_RUNTIME_CHECKS
        if (next_ == buffer_.size())
        {
            input_.read(buffer_);
            next_ = 0;
        }
        return buffer_[next_++];
#else
        std::uint32_t value{};
        verify_in >> value;
        return value;
#endif
    }
};

std::vector<int> ReadParents(int n, Input &read)
{
    std::vector<int> parents(n, -1), degree(n), neighbors(n), leaves;
    leaves.reserve(n);
    for (int i = 1; i < n; ++i)
    {
        const auto u = static_cast<int>(read()), v = static_cast<int>(read());
        ++degree[u];
        ++degree[v];
        neighbors[u] ^= v;
        neighbors[v] ^= u;
    }
    for (int v = 0; v < n; ++v)
    {
        if (degree[v] == 1)
        {
            leaves.push_back(v);
        }
    }
    // A leaf has exactly one remaining neighbor. Peeling the leaf
    // records that neighbor as its parent and leaves one root.
    for (std::size_t i = 0; i < leaves.size(); ++i)
    {
        const auto u = leaves[i];
        if (degree[u] == 1)
        {
            const auto v = neighbors[u];
            parents[u] = v;
            degree[u] = 0;
            neighbors[v] ^= u;
            if (--degree[v] == 1)
            {
                leaves.push_back(v);
            }
        }
    }
    return parents;
}
}

int main()
{
    Input read;
    const auto n = static_cast<int>(read());
    auto count = read();
    std::vector<Affine> values(n);
    for (auto &value : values)
    {
        value = {read(), read()};
    }
    const auto parents = ReadParents(n, read);
    auto tree = LinkCutTree<Affine, Compose>::from_parents(values, parents, Affine{1, 0});
    while (count-- != 0)
    {
        const auto type = read();
        const auto first = static_cast<int>(read());
        if (type == 0)
        {
            const auto last = static_cast<int>(read());
            const auto from = static_cast<int>(read());
            const auto to = static_cast<int>(read());
            tree.cut(first, last);
            tree.link(from, to);
        }
        else if (type == 1)
        {
            tree.set(first, {read(), read()});
        }
        else
        {
            const auto last = static_cast<int>(read());
            const auto x = read();
            const auto result = *tree.path_prod(first, last);
            verify_out << (std::uint64_t{result.a} * x + result.b) % Compose::mod << '\n';
        }
    }
}
