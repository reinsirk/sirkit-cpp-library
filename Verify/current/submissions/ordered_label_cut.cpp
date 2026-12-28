#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: b2ba19621b7377e49a56fcf3ba57956a8f0c167e353cd1526672c0267cb7f822
// Verify: https://atcoder.jp/contests/abc347/tasks/abc347_g
// Submission: https://atcoder.jp/contests/abc347/submissions/81728786

// Library: Graph/Ordered_Label_Cut.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（多値の最小カット）: https://atcoder.jp/contests/abc347/editorial/9671
// 参考（しきい値の制約）: https://atcoder.jp/contests/abc326/editorial/7475
// 参考（同梱の二値最適化）: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Graph/Project_Selection.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/ordered_label_cut.md
//
// API一覧
// OrderedLabelCut(counts): n個の変数を作る。変数iのラベルは[0,k_i)、k_i=counts[i]>=1。O(n)。
// T=Σ(k_i-1)はINT_MAX-2以下。Mは記録した費用の差分・定数・含意の総数。
// 費用関数は64ビット以下の符号付き整数を返し、同じ引数で同じ値を返す。追加中だけ呼び出す。
// add_unary(i,cost): 費用cost(x_i)を加える。償却O(k_i)。
// add_pairwise(i,j,cost): Monge条件を満たす費用cost(x_i,x_j)を加える。償却O(k_i k_j)。
// i==jなら対角成分だけを使う。償却O(k_i)。いずれも費用の評価は1回O(1)とする。
// add_absolute_difference(i,j,weight=1): 非負のweightと|x_i-x_j|の積を加える。償却O(k_i+k_j)。
// fix(i,label): x_iをlabelに固定。異なる値への再固定はdomain_error。O(1)。
// add_implication(i,a,j,b): x_i>=aならx_j>=bを強制。1<=a<k_i、1<=b<k_j。償却O(1)。
// solve() const: OrderedLabelCutResult{cost,labels}に最小費用と各変数で最小の最適ラベルを返す。矛盾はdomain_error。
// O(n+(T+2)^2(T+M+1))時間、O(n+T+M+1)領域。追加後も再計算できる。
// コピーは独立でO(n+M)。移動構築はO(1)、移動元は0変数。項の追加に失敗しても既存の項を保つ。
// 費用の分解に使う差分と最適値はstd::int64_tの範囲内。最小カットの有限辺の容量合計はUINT64_MAX未満。
// 中間和は128ビットで計算し、拡張整数を使えない場合やSIRKIT_FORCE_STANDARD_ARITHMETIC指定時は64ビット2語を使う。
// SKIP_RUNTIME_CHECKSで変数番号・ラベル・しきい値・Monge条件・負の重みの検査を除く。算術超過は例外。
//
// [TwoVariableSubmodularOpt]
// COSTは64bit以下の符号付き整数。true側を始点側とする最小カット。
// 分解途中の符号付きコスト・offsetもCOST範囲内が必要。
// 有限辺容量の総和はmake_unsigned_t<COST>の最大値未満。算術・容量超過は例外。
// V=補助頂点込み頂点数、E=辺数。追加は償却O(1)、集合項はO(|xs|)。
// ctor(n=0)/ctor(n,inf): n変数で構築。旧inf引数の値は不要(厳密制約は内部で表現)。
// init(n,inf=0)/clear(): 項を消去して再構築/変数数を維持して初期化、O(V+E)。clearは残る頂点の辺配列の領域を再利用、確保なし。
// add_single_cost(i,F,T): xi=false/trueのコストF/Tを追加。
// add_psp_constraint(i,j): xi=trueかつxj=falseを禁止。
// add_psp_penalty(i,j,C): xi=trueかつxj=falseに非負コストC。
// add_both_true_profit(i,j,P)/add_both_false_profit(i,j,P): 両方true/falseに非負利得P。
// add_submodular_function(i,j,A,B,C,D): FF/FT/TF/TTのコスト、B+C>=A+D。同一変数はA/Dのみ。
// add_all_true_profit(xs,P)/add_all_false_profit(xs,P): 全てtrue/falseに非負利得P。空集合も獲得、P=0は無操作。
// add_any_true_cost(xs,C)/add_any_false_cost(xs,C): 1個以上true/falseなら非負費用C。空集合は0、C=0は無操作。O(|xs|)。
// add_constant(C): 全割当に定数Cを加算、O(1)。
// force(i,value): xiをvalueに固定。矛盾はsolveでdomain_error。
// add_equality(i,j): xi=xjを強制。
// solve(): 最小コスト、Dinic法O(V^2 E)。再呼出しO(1)、追加後は残余網から再開。
// reconstruct(): 最適割当vector<bool>、未解決ならsolve後に復元、追加分O(n)。
// solve_with_assignment(): {最小コスト,最適割当}を返す。
// empty(): 変数数0ならtrue。O(1)。
// variable_count()/node_count()/edge_count(): 変数数/補助頂点込み頂点数/順方向辺数、O(1)。
// copy/move/swap(other)/swap(a,b): 独立コピー/移動(移動元は空の0変数)/定数時間交換。
// 項追加・init・コピー代入が失敗した場合は、項・変数数・最適値を変更しない（予約済み容量は変わり得る）。
// reserve_nodes(count): 補助頂点込みの頂点容量を予約、O(V)。辺容量の予約ではない。
// operator<<: 現在の順方向辺をfrom->to(flow/capacity)形式で出力、O(E)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PROJECT_SELECTION_CAPACITY_DEFINED
#define SIRKIT_PROJECT_SELECTION_CAPACITY_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
inline std::size_t ProjectIncidentCapacity(std::size_t size, std::size_t capacity,
                                          std::size_t extra, std::size_t maximum) {
    if (extra > maximum - size) throw std::length_error("Project Selection: too many incident edges");
    const auto required = size + extra;
    if (required <= capacity) return capacity;
    const auto growth = capacity > maximum - capacity ? maximum : capacity * 2;
    return std::max(required, growth);
}

inline void CheckProjectIncidentCounts(std::size_t from, std::size_t to) {
    constexpr auto maximum = static_cast<std::size_t>(std::numeric_limits<int>::max());
    if (from >= maximum || to >= maximum)
        throw std::length_error("Project Selection: too many incident edges");
}

inline void CheckProjectVertexCount(std::size_t vertices) {
    if (vertices > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        throw std::length_error("Project Selection: too many vertices");
}
}
#endif
#ifndef SIRKIT_TWO_VARIABLE_SUBMODULAR_OPT_DEFINED
#define SIRKIT_TWO_VARIABLE_SUBMODULAR_OPT_DEFINED

template<class COST = std::int64_t>
class TwoVariableSubmodularOpt {
    static_assert(std::is_integral_v<COST> && std::is_signed_v<COST> && sizeof(COST) <= 8,
                  "COST must be a signed integer of at most 64 bits");
    using Capacity = std::make_unsigned_t<COST>;
    static constexpr Capacity hard_capacity = std::numeric_limits<Capacity>::max();
    struct Edge { int to; int reverse; Capacity capacity; };
    struct Frame { int vertex; Capacity limit; Capacity sent; };
    int n_ = 0;
    int source_ = 0;
    int sink_ = 1;
    COST offset_ = 0;
    Capacity finite_capacity_ = 0;
    Capacity total_flow_ = 0;
    std::size_t edge_count_ = 0;
    bool solved_ = false;
    bool infeasible_ = false;
    std::vector<std::vector<Edge>> graph_{2};
    std::vector<int> level_, cursor_, queue_;
    std::vector<Frame> stack_;

    static int checked_variable_count(int n) {
        if (n < 0 || n > std::numeric_limits<int>::max() - 2)
            throw std::length_error("Project Selection: invalid variable count");
        return n;
    }
    void reserve_incident(int vertex, std::size_t extra) {
        if (extra == 0) return;
        auto& edges = graph_[vertex];
        const auto maximum = std::min(edges.max_size(), static_cast<std::size_t>(std::numeric_limits<int>::max()));
        const auto target = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ProjectIncidentCapacity(
            edges.size(), edges.capacity(), extra, maximum);
        edges.reserve(target);
    }
    static COST checked_add(COST a, COST b) {
        if ((b > 0 && a > std::numeric_limits<COST>::max() - b) ||
            (b < 0 && a < std::numeric_limits<COST>::min() - b))
            throw std::overflow_error("Project Selection: cost overflow");
        return static_cast<COST>(a + b);
    }
    static COST checked_sub(COST a, COST b) {
        if ((b > 0 && a < std::numeric_limits<COST>::min() + b) ||
            (b < 0 && a > std::numeric_limits<COST>::max() + b))
            throw std::overflow_error("Project Selection: cost overflow");
        return static_cast<COST>(a - b);
    }
    static Capacity difference(COST high, COST low) {
        return static_cast<Capacity>(static_cast<Capacity>(high) - static_cast<Capacity>(low));
    }
    void check_variable(int i) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (i < 0 || i >= n_) throw std::out_of_range("Project Selection: variable index");
#else
        (void)i;
#endif
    }
    static void check_nonnegative(COST value) {
#ifndef SKIP_RUNTIME_CHECKS
        if (value < 0) throw std::invalid_argument("Project Selection: negative penalty/profit");
#else
        (void)value;
#endif
    }
    void check_budget(Capacity extra) const {
        if (extra >= hard_capacity - finite_capacity_)
            throw std::overflow_error("Project Selection: finite capacity budget exceeded");
    }
    void add_edge(int from, int to, Capacity cap, bool hard = false) {
        if (!cap || from == to) return;
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckProjectIncidentCounts(graph_[from].size(), graph_[to].size());
        if (!hard) check_budget(cap);
        const int a = static_cast<int>(graph_[from].size());
        const int b = static_cast<int>(graph_[to].size());
        graph_[from].push_back({to, b, cap});
        try { graph_[to].push_back({from, ~a, 0}); }
        catch (...) { graph_[from].pop_back(); throw; }
        if (!hard) finite_capacity_ += cap;
        ++edge_count_;
        solved_ = false;
    }
    int add_node() {
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckProjectVertexCount(graph_.size() + 1);
        const int result = static_cast<int>(graph_.size());
        graph_.emplace_back();
        solved_ = false;
        return result;
    }
    void add_all_profit(const std::vector<int>& xs, COST profit, bool value, bool reward = true) {
        check_nonnegative(profit);
        const COST next = reward ? checked_sub(offset_, profit) : offset_;
        if (xs.empty() || profit == 0) { offset_ = next; return; }
        check_budget(static_cast<Capacity>(profit));
        const bool was_solved = solved_;
        const Capacity old_budget = finite_capacity_;
        const std::size_t old_count = edge_count_;
        const int y = add_node();
        try {
            if (value) add_edge(source_, y, static_cast<Capacity>(profit));
            else add_edge(y, sink_, static_cast<Capacity>(profit));
            for (int x : xs) {
                check_variable(x);
                if (value) add_edge(y, x, hard_capacity, true);
                else add_edge(x, y, hard_capacity, true);
            }
        } catch (...) {
            // 通常処理中に検査し、失敗時だけこの集合項の辺を巻き戻す。
            for (auto it = graph_[y].rbegin(); it != graph_[y].rend(); ++it)
                graph_[it->to].pop_back();
            graph_.pop_back();
            finite_capacity_ = old_budget; edge_count_ = old_count; solved_ = was_solved;
            throw;
        }
        offset_ = next;
    }
    bool bfs() {
        std::fill(level_.begin(), level_.end(), -1);
        level_[source_] = 0;
        queue_.clear();
        queue_.push_back(source_);
        for (std::size_t head = 0; head < queue_.size(); ++head) {
            const int v = queue_[head];
            for (const auto& e : graph_[v]) {
                if (e.capacity == 0 || level_[e.to] >= 0) continue;
                level_[e.to] = level_[v] + 1;
                if (e.to == sink_) return true;
                queue_.push_back(e.to);
            }
        }
        return false;
    }
    Capacity iterative_flow(int start, Capacity limit) {
        stack_.clear();
        stack_.push_back({start, limit, 0});
        for (;;) {
            Frame& frame = stack_.back();
            const int v = frame.vertex;
            if (v == sink_) frame.sent = frame.limit;
            if (frame.sent == frame.limit || cursor_[v] == static_cast<int>(graph_[v].size())) {
                const Capacity sent = frame.sent;
                stack_.pop_back();
                if (stack_.empty()) return sent;
                Frame& parent = stack_.back();
                Edge& edge = graph_[parent.vertex][cursor_[parent.vertex]];
                edge.capacity -= sent;
                graph_[edge.to][edge.reverse < 0 ? ~edge.reverse : edge.reverse].capacity += sent;
                parent.sent += sent;
                if (parent.sent != parent.limit) ++cursor_[parent.vertex];
                continue;
            }
            Edge& edge = graph_[v][cursor_[v]];
            if (edge.capacity == 0 || level_[edge.to] != level_[v] + 1) {
                ++cursor_[v];
                continue;
            }
            stack_.push_back({edge.to, std::min(static_cast<Capacity>(frame.limit - frame.sent), edge.capacity), 0});
        }
    }
    Capacity bounded_flow(int v, Capacity limit, unsigned depth = 64) {
        if (v == sink_) return limit;
        if (depth == 0) [[unlikely]] return iterative_flow(v, limit);
        Capacity sent = 0;
        for (int& i = cursor_[v]; i < static_cast<int>(graph_[v].size()); ++i) {
            Edge& edge = graph_[v][i];
            if (edge.capacity == 0 || level_[edge.to] != level_[v] + 1) continue;
            const Capacity flow = bounded_flow(edge.to, std::min(static_cast<Capacity>(limit - sent), edge.capacity), depth - 1);
            edge.capacity -= flow;
            graph_[edge.to][edge.reverse < 0 ? ~edge.reverse : edge.reverse].capacity += flow;
            sent += flow;
            if (sent == limit) break;
        }
        if (sent < limit) level_[v] = -1;
        return sent;
    }
    bool bfs_sparse() {
        // sink以外の訪問頂点は通常のBFSキューに残る。疎いときだけ個別に戻す。
        if (queue_.size() > level_.size() / 4) std::fill(level_.begin(), level_.end(), -1);
        else {
            for (int v : queue_) level_[v] = -1;
            level_[sink_] = -1;
        }
        level_[source_] = 0;
        queue_.clear();
        queue_.push_back(source_);
        for (std::size_t head = 0; head < queue_.size(); ++head) {
            const int v = queue_[head];
            for (const auto& e : graph_[v]) {
                if (e.capacity == 0 || level_[e.to] >= 0) continue;
                level_[e.to] = level_[v] + 1;
                if (e.to == sink_) return true;
                queue_.push_back(e.to);
            }
        }
        return false;
    }
    void solve_sparse_flow() {
        level_.resize(graph_.size(), -1); cursor_.resize(graph_.size());
        queue_.reserve(graph_.size()); stack_.reserve(graph_.size());
        while (bfs_sparse()) {
            if (queue_.size() > cursor_.size() / 4) std::fill(cursor_.begin(), cursor_.end(), 0);
            else for (int v : queue_) cursor_[v] = 0;
            const Capacity remaining = static_cast<Capacity>(finite_capacity_ - total_flow_ + Capacity{1});
            const Capacity added = bounded_flow(source_, remaining);
            total_flow_ += added;
            if (total_flow_ > finite_capacity_) {
                infeasible_ = true;
                throw std::domain_error("Project Selection: contradictory constraints");
            }
        }
    }
    COST answer() const {
        if (offset_ >= 0) {
            if (total_flow_ > static_cast<Capacity>(std::numeric_limits<COST>::max() - offset_))
                throw std::overflow_error("Project Selection: optimum is out of COST range");
            return static_cast<COST>(offset_ + static_cast<COST>(total_flow_));
        }
        const Capacity magnitude = static_cast<Capacity>(Capacity{0} - static_cast<Capacity>(offset_));
        if (total_flow_ >= magnitude) {
            const Capacity positive = total_flow_ - magnitude;
            if (positive > static_cast<Capacity>(std::numeric_limits<COST>::max()))
                throw std::overflow_error("Project Selection: optimum is out of COST range");
            return static_cast<COST>(positive);
        }
        const Capacity negative = magnitude - total_flow_;
        if (negative == static_cast<Capacity>(std::numeric_limits<COST>::max()) + Capacity{1})
            return std::numeric_limits<COST>::min();
        return static_cast<COST>(-static_cast<COST>(negative));
    }

public:
    TwoVariableSubmodularOpt() = default;
    TwoVariableSubmodularOpt(const TwoVariableSubmodularOpt&) = default;
    TwoVariableSubmodularOpt& operator=(const TwoVariableSubmodularOpt& other) {
        if (this != &other) { TwoVariableSubmodularOpt copy(other); swap(copy); }
        return *this;
    }
    TwoVariableSubmodularOpt(TwoVariableSubmodularOpt&& other) : TwoVariableSubmodularOpt() { swap(other); }
    TwoVariableSubmodularOpt& operator=(TwoVariableSubmodularOpt&& other) {
        if (this != &other) { TwoVariableSubmodularOpt moved(std::move(other)); swap(moved); }
        return *this;
    }
    void swap(TwoVariableSubmodularOpt& other) noexcept {
        using std::swap;
        swap(n_, other.n_); swap(source_, other.source_); swap(sink_, other.sink_);
        swap(offset_, other.offset_); swap(finite_capacity_, other.finite_capacity_);
        swap(total_flow_, other.total_flow_); swap(edge_count_, other.edge_count_);
        swap(solved_, other.solved_); swap(infeasible_, other.infeasible_);
        graph_.swap(other.graph_); level_.swap(other.level_); cursor_.swap(other.cursor_);
        queue_.swap(other.queue_); stack_.swap(other.stack_);
    }
    explicit TwoVariableSubmodularOpt(int n)
        : n_(checked_variable_count(n)), source_(n_), sink_(n_ + 1), graph_(static_cast<std::size_t>(n_) + 2) {}
    TwoVariableSubmodularOpt(int n, COST /*inf*/) : TwoVariableSubmodularOpt(n) {}
    void init(int n, COST /*inf*/ = 0) {
        if (n < 0 || n > std::numeric_limits<int>::max() - 2)
            throw std::length_error("Project Selection: invalid variable count");
        std::vector<std::vector<Edge>> fresh(static_cast<std::size_t>(n) + 2);
        graph_.swap(fresh);
        n_ = n; source_ = n; sink_ = n + 1;
        offset_ = 0; finite_capacity_ = 0; total_flow_ = 0; edge_count_ = 0;
        solved_ = false; infeasible_ = false;
        level_.clear(); cursor_.clear(); queue_.clear(); stack_.clear();
    }
    void clear() noexcept {
        graph_.resize(static_cast<std::size_t>(n_) + 2);
        for (auto& edges : graph_) edges.clear();
        offset_ = 0; finite_capacity_ = 0; total_flow_ = 0; edge_count_ = 0;
        solved_ = false; infeasible_ = false;
        level_.clear(); cursor_.clear(); queue_.clear(); stack_.clear();
    }
    bool empty() const noexcept { return n_ == 0; }
    friend void swap(TwoVariableSubmodularOpt& a, TwoVariableSubmodularOpt& b) noexcept { a.swap(b); }
    void add_constant(COST cost) { offset_ = checked_add(offset_, cost); }
    void add_single_cost(int xi, COST false_cost, COST true_cost) {
        check_variable(xi);
        const COST small = std::min(false_cost, true_cost);
        const COST next_offset = checked_add(offset_, small);
        const Capacity cap = false_cost >= true_cost ? difference(false_cost, true_cost) : difference(true_cost, false_cost);
        if (false_cost >= true_cost) add_edge(source_, xi, cap);
        else add_edge(xi, sink_, cap);
        offset_ = next_offset;
    }
    void add_psp_constraint(int xi, int xj) {
        check_variable(xi); check_variable(xj);
        add_edge(xi, xj, hard_capacity, true);
    }
    void add_psp_penalty(int xi, int xj, COST cost) {
        check_variable(xi); check_variable(xj); check_nonnegative(cost);
        add_edge(xi, xj, static_cast<Capacity>(cost));
    }
    void add_both_true_profit(int xi, int xj, COST profit) {
        check_variable(xi); check_variable(xj); check_nonnegative(profit);
        const COST next_offset = checked_sub(offset_, profit);
        const Capacity p = static_cast<Capacity>(profit);
        if (xi == xj) check_budget(p);
        else { check_budget(p); if (p >= hard_capacity - finite_capacity_ - p) throw std::overflow_error("Project Selection: finite capacity budget exceeded"); }
        if (p != 0) {
            reserve_incident(source_, 1);
            reserve_incident(xi, xi == xj ? 1 : 2);
            if (xi != xj) reserve_incident(xj, 1);
        }
        add_edge(source_, xi, p);
        add_edge(xi, xj, p);
        offset_ = next_offset;
    }
    void add_both_false_profit(int xi, int xj, COST profit) {
        check_variable(xi); check_variable(xj); check_nonnegative(profit);
        const COST next_offset = checked_sub(offset_, profit);
        const Capacity p = static_cast<Capacity>(profit);
        if (xi == xj) check_budget(p);
        else { check_budget(p); if (p >= hard_capacity - finite_capacity_ - p) throw std::overflow_error("Project Selection: finite capacity budget exceeded"); }
        if (p != 0) {
            reserve_incident(sink_, 1);
            reserve_incident(xj, xi == xj ? 1 : 2);
            if (xi != xj) reserve_incident(xi, 1);
        }
        add_edge(xj, sink_, p);
        add_edge(xi, xj, p);
        offset_ = next_offset;
    }
    void add_submodular_function(int xi, int xj, COST A, COST B, COST C, COST D) {
        check_variable(xi); check_variable(xj);
        if (xi == xj) { add_single_cost(xi, A, D); return; }
        // 2項ずつ差を取ることで、B+CやA+Dの符号付きoverflowを避ける。
        const COST first = checked_sub(D, B);
        const COST second = checked_sub(B, A);
        // capacity = (C-A) - (D-B)。正負別にunsignedで正確に求める。
        Capacity cap = 0;
        if (C >= A) {
            cap = difference(C, A);
            if (first >= 0) {
#ifndef SKIP_RUNTIME_CHECKS
                if (cap < static_cast<Capacity>(first)) throw std::invalid_argument("Project Selection: not submodular");
#endif
                cap -= static_cast<Capacity>(first);
            } else {
                const Capacity extra = static_cast<Capacity>(Capacity{0} - static_cast<Capacity>(first));
                if (cap > hard_capacity - extra) throw std::overflow_error("Project Selection: submodular capacity overflow");
                cap += extra;
            }
        } else {
#ifndef SKIP_RUNTIME_CHECKS
            if (first >= 0) throw std::invalid_argument("Project Selection: not submodular");
#endif
            const Capacity positive = static_cast<Capacity>(Capacity{0} - static_cast<Capacity>(first));
            const Capacity negative = difference(A, C);
#ifndef SKIP_RUNTIME_CHECKS
            if (positive < negative) throw std::invalid_argument("Project Selection: not submodular");
#endif
            cap = positive - negative;
        }
        COST next = checked_add(offset_, A);
        next = checked_add(next, std::min(COST{0}, first));
        next = checked_add(next, std::min(COST{0}, second));
        const Capacity one = first < 0 ? static_cast<Capacity>(Capacity{0} - static_cast<Capacity>(first)) : static_cast<Capacity>(first);
        const Capacity two = second < 0 ? static_cast<Capacity>(Capacity{0} - static_cast<Capacity>(second)) : static_cast<Capacity>(second);
        check_budget(cap);
        if (one >= hard_capacity - finite_capacity_ - cap || two >= hard_capacity - finite_capacity_ - cap - one)
            throw std::overflow_error("Project Selection: finite capacity budget exceeded");
        // 複数辺の追加前に必要な容量を確保し、確保失敗時は項全体を未追加に保つ。
        reserve_incident(xi, std::size_t(one != 0) + std::size_t(cap != 0));
        reserve_incident(xj, std::size_t(two != 0) + std::size_t(cap != 0));
        reserve_incident(source_, std::size_t(one != 0 && first <= 0) + std::size_t(two != 0 && second <= 0));
        reserve_incident(sink_, std::size_t(one != 0 && first > 0) + std::size_t(two != 0 && second > 0));
        add_edge(first <= 0 ? source_ : xi, first <= 0 ? xi : sink_, one);
        add_edge(second <= 0 ? source_ : xj, second <= 0 ? xj : sink_, two);
        add_edge(xi, xj, cap);
        offset_ = next;
    }
    void add_all_true_profit(const std::vector<int>& xs, COST profit) { add_all_profit(xs, profit, true); }
    void add_all_false_profit(const std::vector<int>& xs, COST profit) { add_all_profit(xs, profit, false); }
    void add_any_true_cost(const std::vector<int>& xs, COST cost) { add_all_profit(xs, cost, false, false); }
    void add_any_false_cost(const std::vector<int>& xs, COST cost) { add_all_profit(xs, cost, true, false); }
    void force(int xi, bool value) {
        check_variable(xi);
        add_edge(value ? source_ : xi, value ? xi : sink_, hard_capacity, true);
    }
    void add_equality(int xi, int xj) {
        check_variable(xi); check_variable(xj);
        if (xi == xj) return;
        reserve_incident(xi, 2); reserve_incident(xj, 2);
        add_edge(xi, xj, hard_capacity, true);
        add_edge(xj, xi, hard_capacity, true);
    }
    COST solve() {
        if (infeasible_) throw std::domain_error("Project Selection: contradictory constraints");
        if (!solved_) {
            if (graph_.size() >= 65536) solve_sparse_flow();
            else {
                level_.resize(graph_.size(), -1); cursor_.resize(graph_.size());
                queue_.reserve(graph_.size()); stack_.reserve(graph_.size());
                while (bfs()) {
                    std::fill(cursor_.begin(), cursor_.end(), 0);
                    const Capacity remaining = static_cast<Capacity>(finite_capacity_ - total_flow_ + Capacity{1});
                    const Capacity added = bounded_flow(source_, remaining);
                    total_flow_ += added;
                    if (total_flow_ > finite_capacity_) {
                        infeasible_ = true;
                        throw std::domain_error("Project Selection: contradictory constraints");
                    }
                }
            }
            solved_ = true;
        }
        return answer();
    }
    std::vector<bool> reconstruct() {
        (void)solve();
        std::vector<bool> result(static_cast<std::size_t>(n_));
        for (int i = 0; i < n_; ++i) result[i] = level_[i] >= 0;
        return result;
    }
    std::pair<COST, std::vector<bool>> solve_with_assignment() {
        COST value = solve();
        return {value, reconstruct()};
    }
    int variable_count() const noexcept { return n_; }
    int node_count() const noexcept { return static_cast<int>(graph_.size()); }
    std::size_t edge_count() const noexcept { return edge_count_; }
    void reserve_nodes(std::size_t count) {
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckProjectVertexCount(count);
        graph_.reserve(count);
    }
    friend std::ostream& operator<<(std::ostream& out, const TwoVariableSubmodularOpt& optimizer) {
        // reverseの符号で順方向辺を識別し、補助的な辺一覧の保存を省く。
        for (int from = 0; from < static_cast<int>(optimizer.graph_.size()); ++from) {
            for (const Edge& edge : optimizer.graph_[from]) {
                if (edge.reverse < 0) continue;
                const Edge& reverse = optimizer.graph_[edge.to][edge.reverse];
                out << from << "->" << edge.to << '(' << static_cast<std::uint64_t>(reverse.capacity) << '/';
                // 逆辺も含めた対の合計は、追加時の容量に等しい。
                out << static_cast<std::uint64_t>(static_cast<Capacity>(edge.capacity + reverse.capacity)) << ")\n";
            }
        }
        return out;
    }
};
#endif

#ifndef SIRKIT_ORDERED_LABEL_CUT_DEFINED
#define SIRKIT_ORDERED_LABEL_CUT_DEFINED

struct OrderedLabelCutResult
{
    std::int64_t cost;
    std::vector<int> labels;
};

class OrderedLabelCut
{
    struct Variable
    {
        int first, count, fixed = -1;

        int node(int level) const noexcept
        {
            return first + level - 1;
        }
    };

    // toが負なら単項、さらにfromも負なら定数。
    struct Term
    {
        int from, to;
        std::int64_t cost;
    };
    std::vector<Variable> vars_;
    std::vector<Term> terms_;
    std::vector<std::pair<int, int>> implications_;
    int total_ = 0;

    const Variable &variable(std::size_t i) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= vars_.size())
        {
            throw std::out_of_range("OrderedLabelCut: variable index");
        }
#endif
        return vars_[i];
    }

    static std::int64_t difference(std::int64_t x, std::int64_t y)
    {
        // 差は符号なしで計算し、被減数と減数の符号が異なるときだけ符号反転を調べる。
        const auto z = static_cast<std::int64_t>(static_cast<std::uint64_t>(x) - static_cast<std::uint64_t>(y));
        if (((x ^ y) & (x ^ z)) < 0)
        {
            throw std::overflow_error("OrderedLabelCut: difference overflow");
        }
        return z;
    }

    // 各項の寄与は64ビット以下。1項16バイト以上なので、全項の和も符号付き128ビットに収まる。
#if defined(__SIZEOF_INT128__) && (defined(__GNUC__) || defined(__clang__)) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
    using Wide = __int128_t;
#else
    struct Wide
    {
        std::int64_t high;
        std::uint64_t low;

        constexpr Wide(std::int64_t value = 0) noexcept
            : high(value >> 63), low(static_cast<std::uint64_t>(value))
        {
        }

        friend constexpr Wide operator+(Wide a, Wide b) noexcept
        {
            a.low += b.low;
            a.high += b.high + (a.low < b.low);
            return a;
        }

        friend constexpr Wide operator-(Wide a, Wide b) noexcept
        {
            a.high -= b.high + (a.low < b.low);
            a.low -= b.low;
            return a;
        }

        friend constexpr bool operator<(Wide a, Wide b) noexcept
        {
            return a.high < b.high || (a.high == b.high && a.low < b.low);
        }

        friend constexpr bool operator==(Wide a, Wide b) noexcept
        {
            return a.high == b.high && a.low == b.low;
        }

        explicit constexpr operator std::int64_t() const noexcept
        {
            return static_cast<std::int64_t>(low);
        }
    };
#endif
    static std::int64_t narrow(Wide value)
    {
        if (value < Wide(std::numeric_limits<std::int64_t>::min()) || Wide(std::numeric_limits<std::int64_t>::max()) < value)
        {
            throw std::overflow_error("OrderedLabelCut: cost overflow");
        }
        return static_cast<std::int64_t>(value);
    }

    template <class Append>
    void append(Append body)
    {
        const auto saved = terms_.size();
        try
        {
            body();
        }
        catch (...)
        {
            terms_.resize(saved);
            throw;
        }
    }

    void add(int from, int to, std::int64_t cost)
    {
        if (cost != 0)
        {
            terms_.push_back({from, to, cost});
        }
    }

    template <class Cost>
    static bool diagonal_minimum(int count, Cost &cost)
    {
        const std::int64_t base = cost(0, 0);
        for (int a = 1; a < count; ++a)
        {
            if (cost(a, a) != base || cost(a, a - 1) < base || cost(a - 1, a) < base)
            {
                return false;
            }
        }
        return true;
    }

    // a行目と直前の行との差を、0列目からstop-1列目まで調べる。差の減少分を辺にする。
    template <class Cost>
    void add_row(Variable x, Variable y, int a, int stop, int last, Cost &cost)
    {
        std::int64_t previous = difference(cost(a, 0), cost(a - 1, 0));
        for (int b = 1; b < stop; ++b)
        {
            const auto current = difference(cost(a, b), cost(a - 1, b));
#ifndef SKIP_RUNTIME_CHECKS
            if (current > previous)
            {
                throw std::invalid_argument("OrderedLabelCut: not Monge");
            }
#endif
            add(x.node(a), y.node(b), difference(previous, current));
            previous = current;
        }
        add(x.node(a), last, previous);
    }

public:
    explicit OrderedLabelCut(const std::vector<int> &counts)
    {
        vars_.reserve(counts.size());
        for (int count : counts)
        {
            if (count < 1 || count - 1 > std::numeric_limits<int>::max() - 2 - total_)
            {
                throw std::length_error("OrderedLabelCut: invalid label count");
            }
            vars_.push_back({total_, count});
            total_ += count - 1;
        }
    }

    OrderedLabelCut(const OrderedLabelCut &) = default;
    OrderedLabelCut(OrderedLabelCut &&other) noexcept
    {
        vars_.swap(other.vars_);
        terms_.swap(other.terms_);
        implications_.swap(other.implications_);
        std::swap(total_, other.total_);
    }

    OrderedLabelCut &operator=(OrderedLabelCut other) noexcept
    {
        vars_.swap(other.vars_);
        terms_.swap(other.terms_);
        implications_.swap(other.implications_);
        std::swap(total_, other.total_);
        return *this;
    }

    template <class Cost>
    void add_unary(std::size_t i, Cost cost)
    {
        using Value = std::remove_cvref_t<decltype(cost(0))>;
        static_assert(std::is_integral_v<Value> && std::is_signed_v<Value> && sizeof(Value) <= 8);
        const auto x = variable(i);
        append([&]
               {
                   std::int64_t previous = cost(0);
                   add(-1, -1, previous);
                   for (int a = 1; a < x.count; ++a)
                   {
                       const std::int64_t current = cost(a);
                       add(x.node(a), -1, difference(current, previous));
                       previous = current;
                   }
               });
    }

    template <class Cost>
    void add_pairwise(std::size_t i, std::size_t j, Cost cost)
    {
        using Value = std::remove_cvref_t<decltype(cost(0, 0))>;
        static_assert(std::is_integral_v<Value> && std::is_signed_v<Value> && sizeof(Value) <= 8);
        const auto x = variable(i), y = variable(j);
        if (i == j)
        {
            add_unary(i, [&](int a)
                      {
                          return cost(a, a);
                      });
            return;
        }
        append([&]
               {
                   // 対角成分が共通の最小値なら、単項を増やさず二つの三角形を独立に表せる。
                   if (x.count == y.count && diagonal_minimum(x.count, cost))
                   {
                       add(-1, -1, cost(0, 0));
                       auto transpose = [&](int a, int b)
                       {
                           return cost(b, a);
                       };
                       for (int a = 1; a < x.count; ++a)
                       {
                           add_row(x, y, a, a, y.node(a), cost);
                           add_row(y, x, a, a, x.node(a), transpose);
                       }
                       return;
                   }
                   add_unary(j, [&](int b)
                             {
                                 return cost(0, b);
                             });
                   for (int a = 1; a < x.count; ++a)
                   {
                       add_row(x, y, a, y.count, -1, cost);
                   }
               });
    }

    void add_absolute_difference(std::size_t i, std::size_t j, std::int64_t weight = 1)
    {
        auto x = variable(i), y = variable(j);
#ifndef SKIP_RUNTIME_CHECKS
        if (weight < 0)
        {
            throw std::invalid_argument("OrderedLabelCut: negative weight");
        }
#endif
        if (i == j || weight == 0)
        {
            return;
        }
        if (x.count > y.count)
        {
            std::swap(x, y);
        }
        append([&]
               {
                   for (int a = 1; a < x.count; ++a)
                   {
                       add(x.node(a), y.node(a), weight);
                       add(y.node(a), x.node(a), weight);
                   }
                   for (int a = x.count; a < y.count; ++a)
                   {
                       add(y.node(a), -1, weight);
                   }
               });
    }

    void fix(std::size_t i, int label)
    {
        const auto x = variable(i);
#ifndef SKIP_RUNTIME_CHECKS
        if (label < 0 || label >= x.count)
        {
            throw std::out_of_range("OrderedLabelCut: label");
        }
#endif
        if (x.fixed >= 0 && x.fixed != label)
        {
            throw std::domain_error("OrderedLabelCut: conflicting labels");
        }
        vars_[i].fixed = label;
    }

    void add_implication(std::size_t i, int a, std::size_t j, int b)
    {
        const auto x = variable(i), y = variable(j);
#ifndef SKIP_RUNTIME_CHECKS
        if (a < 1 || a >= x.count || b < 1 || b >= y.count)
        {
            throw std::out_of_range("OrderedLabelCut: threshold");
        }
#endif
        implications_.emplace_back(x.node(a), y.node(b));
    }

    OrderedLabelCutResult solve() const
    {
        std::vector<int> labels;
        labels.reserve(vars_.size());
        if (terms_.empty() && implications_.empty())
        {
            for (auto x : vars_)
            {
                labels.push_back(std::max(0, x.fixed));
            }
            return {0, std::move(labels)};
        }
        // 固定変数のしきい値は真偽が決まっているので、グラフから除く。
        constexpr int kFalse = -2, kTrue = -1;
        std::vector<int> id(total_);
        int nodes = 0;
        for (auto x : vars_)
        {
            for (int a = 1; a < x.count; ++a)
            {
                id[x.node(a)] = x.fixed < 0 ? nodes++ : (a <= x.fixed ? kTrue : kFalse);
            }
        }
        TwoVariableSubmodularOpt<> cut(nodes);
        for (auto [from, to] : implications_)
        {
            const int u = id[from], v = id[to];
            if (u >= 0 && v >= 0)
            {
                cut.add_psp_constraint(u, v);
            }
            else if (u == kTrue && v == kFalse)
            {
                throw std::domain_error("OrderedLabelCut: conflicting implication");
            }
            else if (u == kTrue && v >= 0)
            {
                cut.force(v, true);
            }
            else if (u >= 0 && v == kFalse)
            {
                cut.force(u, false);
            }
        }
        // 同じしきい値にかかる費用は、固定した端点の分も含めて合算する。
        Wide offset = 0;
        std::vector<Wide> linear(nodes);
        for (auto [from, to, cost] : terms_)
        {
            const int u = from < 0 ? kTrue : id[from];
            const int v = to < 0 ? kFalse : id[to];
            if (u >= 0 && v >= 0)
            {
                cut.add_psp_penalty(u, v, cost);
            }
            else if (u == kTrue && v == kFalse)
            {
                offset = offset + cost;
            }
            else if (u == kTrue && v >= 0)
            {
                offset = offset + cost;
                linear[v] = linear[v] - cost;
            }
            else if (u >= 0 && v == kFalse)
            {
                linear[u] = linear[u] + cost;
            }
        }
        if (cut.edge_count() == 0)
        {
            // 制約や二項が残らなければ、各変数の累積和が最小になる最初の位置を選ぶ。
            for (auto x : vars_)
            {
                int label = std::max(0, x.fixed);
                if (x.fixed < 0)
                {
                    Wide prefix = 0, best = 0;
                    for (int a = 1; a < x.count; ++a)
                    {
                        prefix = prefix + linear[id[x.node(a)]];
                        if (prefix < best)
                        {
                            best = prefix;
                            label = a;
                        }
                    }
                    offset = offset + best;
                }
                labels.push_back(label);
            }
            return {narrow(offset), std::move(labels)};
        }
        for (auto x : vars_)
        {
            if (x.fixed < 0)
            {
                for (int a = 2; a < x.count; ++a)
                {
                    cut.add_psp_constraint(id[x.node(a)], id[x.node(a - 1)]);
                }
            }
        }
        // 流量は2^64-1未満。二値ソルバが「流量 + INT64_MIN」を符号付き64ビットで返せるようにする。
        constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
        constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
        cut.add_constant(kMin);
        for (int v = 0; v < nodes; ++v)
        {
            Wide amount = linear[v];
            if (amount == 0)
            {
                continue;
            }
            const bool negative = amount < 0;
            if (negative)
            {
                offset = offset + amount;
                amount = Wide(0) - amount;
            }
            // 負の係数では、しきい値を満たさなかったときに絶対値を払う。
            auto charge = [&](std::int64_t cost)
            {
                cut.add_single_cost(v, negative ? cost : 0, negative ? 0 : cost);
            };
            if (Wide(kMax) < amount)
            {
                charge(kMax);
                amount = amount - kMax;
            }
            charge(narrow(amount));
        }
        auto [value, selected] = cut.solve_with_assignment();
        for (auto x : vars_)
        {
            int label = x.fixed;
            if (label < 0)
            {
                label = 0;
                while (label + 1 < x.count && selected[id[x.node(label + 1)]])
                {
                    ++label;
                }
            }
            labels.push_back(label);
        }
        return {narrow(offset + value - kMin), std::move(labels)};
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

#include <vector>

int main()
{
    int n{};
    verify_in >> n;
    // 残った0をすべて1に変えても差は増えない。値1～5をラベル0～4に対応させる。
    sirkit::OrderedLabelCut cut(std::vector<int>(n * n, 5));
    for (int v = 0; v < n * n; ++v)
    {
        int value{};
        verify_in >> value;
        if (value != 0)
        {
            cut.fix(v, value - 1);
        }
    }
    const auto squared = [](int x, int y)
    {
        return (x - y) * (x - y);
    };
    for (int v = 0; v < n * n; ++v)
    {
        if (v >= n)
        {
            cut.add_pairwise(v - n, v, squared);
        }
        if (v % n != 0)
        {
            cut.add_pairwise(v - 1, v, squared);
        }
    }
    const auto result = cut.solve();
    for (int v = 0; v < n * n; ++v)
    {
        verify_out << result.labels[v] + 1 << ((v + 1) % n ? ' ' : '\n');
    }
}
