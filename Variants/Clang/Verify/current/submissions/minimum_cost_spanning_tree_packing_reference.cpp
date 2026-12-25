// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: ローカル独立検査

// Library: Graph/Minimum_Cost_Spanning_Tree_Packing.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Graph/Minimum_Cost_Spanning_Tree_Packing.cpp
// 参考（Roskind–Tarjan の全域木パッキング）: https://doi.org/10.1287/moor.10.4.701
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/minimum_cost_spanning_tree_packing.md
//
// API一覧
// SpanningTreePackingEdge{from,to,weight}: 0始まりの無向辺。重みは符号付き64ビット。
// minimum_cost_spanning_tree_packing(n,edges,k): 辺を共有しないk本の全域木の総費用を最小化する。
// SpanningTreePacking{cost,trees}: 最小費用と各木の入力辺番号列。多重辺・負の重み可。自己辺は使わない。
// 不可能ならnullopt。k=0なら費用0の空列。最小費用がint64_tの範囲外ならoverflow_error。
// 頂点数n、辺数m。O(1+m log(m+1)+(kn)^2)時間、O(1+m+kn)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_MINIMUM_COST_SPANNING_TREE_PACKING_DEFINED
#define SIRKIT_MINIMUM_COST_SPANNING_TREE_PACKING_DEFINED

struct SpanningTreePackingEdge
{
    int from;
    int to;
    std::int64_t weight;
};

struct SpanningTreePacking
{
    std::int64_t cost;
    std::vector<std::vector<std::size_t>> trees;
};

namespace detail
{
class TreePacking
{
    struct Components
    {
        std::vector<int> parents;

        explicit Components(int n) : parents(n, -1) {}

        // 問い合わせた点の深さを 1 以下に戻す。深さが増すのは小さい側での併合時だけ。
        int root(int x)
        {
            int r = parents[x];
            if (r < 0) return x;
            while (parents[r] >= 0) r = parents[r];
            parents[x] = r;
            return r;
        }

        bool connected(int x, int y) { return root(x) == root(y); }

        // 小さい成分の側が y になるよう、必要なら両端を入れ替える。
        void merge(int &x, int &y)
        {
            int a = root(x), b = root(y);
            if (a == b) return;
            if (parents[a] > parents[b])
            {
                std::swap(a, b);
                std::swap(x, y);
            }
            parents[a] += parents[b];
            parents[b] = a;
        }
    };

    struct Forest
    {
        struct Link
        {
            int parent = -1;
            std::size_t id = 0;
        };

        Components parts;
        std::vector<Link> up;
        std::vector<std::size_t> seen;

        explicit Forest(int n) : parts(n), up(n), seen(n, std::size_t(-1)) {}

        // y の親を x にし、取り除く辺の子 stop（省略時は根）まで親子を反転する。
        void attach(int x, int y, std::size_t id, int stop = -1)
        {
            for (;;)
            {
                const auto old = up[y];
                up[y] = {x, id};
                if (y == stop || old.parent < 0) return;
                x = y;
                y = old.parent;
                id = old.id;
            }
        }
    };

    struct Step
    {
        int from;
        int to;
        std::size_t id;
        std::size_t previous;
    };

    int k_;
    std::vector<Forest> forests_;
    Components tight_{0};
    std::vector<Step> queue_;

    void augment(int color, std::size_t i)
    {
        int x = queue_[i].from, y = queue_[i].to;
        forests_[color].parts.merge(x, y);
        // 最後の辺も探索の始点側からつなぐ。交換で外す辺の向きを保つため。
        int stop = -1;
        for (;;)
        {
            const auto &step = queue_[i];
            forests_[color].attach(step.from, step.to, step.id, stop);
            if (i == 0) return;
            stop = step.to;
            i = step.previous;
            color = color == 0 ? k_ - 1 : color - 1;
        }
    }

    template<bool Contract>
    bool exchange(int x, int y, std::size_t id)
    {
        const auto block = [&](int u) { return Contract ? tight_.root(u) : u; };
        queue_.clear();
        queue_.push_back({x, y, id, 0});
        std::size_t head = 0;
        int color = 0;
        const int origin = block(x);
        while (head < queue_.size())
        {
            auto &forest = forests_[color];
            if (forest.seen[origin] != id)
            {
                forest.attach(-1, x, 0);
                forest.seen[origin] = id;
            }
            const auto end = queue_.size();
            for (; head < end; ++head)
            {
                // 一方の端は訪問済み。もう一端から経路の未訪問部分だけをたどる。
                int v = queue_[head].to;
                const auto first = queue_.size();
                int part = block(v);
                while (forest.seen[part] != id)
                {
                    const auto [u, old_id] = forest.up[v];
                    if (u < 0)
                    {
                        augment(color, head);
                        return true;
                    }
                    const int parent = block(u);
                    // 全ての森が同じ頂点集合を内部だけでつなぐなら、そこを 1 頂点とみなす。
                    if (!Contract || part != parent)
                    {
                        queue_.push_back({u, v, old_id, head});
                        forest.seen[part] = id;
                    }
                    v = u;
                    part = parent;
                }
                // 次の森でも、親側の頂点を先に訪問する。
                std::reverse(queue_.begin() + first, queue_.end());
            }
            if (++color == k_) color = 0;
        }
        return false;
    }

public:
    TreePacking(int n, int k) : k_(k)
    {
        forests_.reserve(k);
        for (int i = 0; i < k; ++i) forests_.emplace_back(n);
    }

    bool insert(int x, int y, std::size_t id)
    {
        const bool contracted = !tight_.parents.empty();
        if (contracted && tight_.connected(x, y)) return false;
        // 森 i+1 の連結成分は森 i の連結成分に含まれる。直接入る最初の森を探す。
        int left = 0, right = k_;
        while (left < right)
        {
            const int mid = left + (right - left) / 2;
            if (forests_[mid].parts.connected(x, y)) left = mid + 1;
            else right = mid;
        }
        if (left < k_)
        {
            auto &forest = forests_[left];
            forest.parts.merge(x, y);
            forest.attach(x, y, id);
            return true;
        }
        if (k_ == 1) return false;
        if (contracted ? exchange<true>(x, y, id) : exchange<false>(x, y, id)) return true;
        if (!contracted) tight_.parents.assign(forests_.front().up.size(), -1);
        // 失敗したら到達集合は飽和している。以後は集合内の辺をまとめて除外できる。
        for (const auto &step : queue_)
        {
            int v = step.to;
            tight_.merge(x, v);
        }
        return false;
    }

    SpanningTreePacking result(std::int64_t cost) const
    {
        SpanningTreePacking answer{cost, {}};
        answer.trees.reserve(k_);
        for (const auto &forest : forests_)
        {
            auto &ids = answer.trees.emplace_back();
            ids.reserve(forest.up.size() - 1);
            for (const auto &link : forest.up)
            {
                if (link.parent >= 0) ids.push_back(link.id);
            }
        }
        return answer;
    }
};

// n >= 2、k >= 1、必要な辺数が入力辺数以下の場合を扱う。
inline std::optional<SpanningTreePacking> PackSpanningTrees(
    int n, std::span<const SpanningTreePackingEdge> edges, int k)
{
    const auto needed = static_cast<std::size_t>(k) * (n - 1);
    std::vector<std::size_t> ids;
    ids.reserve(edges.size());
    bool sorted = true;
    auto last = std::numeric_limits<std::int64_t>::min();
    for (std::size_t i = 0; i < edges.size(); ++i)
    {
        const int u = edges[i].from, v = edges[i].to;
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= n || v < 0 || v >= n) throw std::out_of_range("tree packing: endpoint");
#endif
        if (u != v) ids.push_back(i);
        sorted &= last <= edges[i].weight;
        last = edges[i].weight;
    }
    if (ids.size() < needed) return std::nullopt;
    const auto less = [&](std::size_t i, std::size_t j)
    {
        return edges[i].weight == edges[j].weight ? i < j : edges[i].weight < edges[j].weight;
    };
    if (!sorted) std::sort(ids.begin(), ids.end(), less);

    TreePacking packing(n, k);
    std::size_t selected = 0;
    for (const auto id : ids)
    {
        if (packing.insert(edges[id].from, edges[id].to, id))
        {
            ids[selected++] = id;
            if (selected == needed) break;
        }
    }
    if (selected < needed) return std::nullopt;

    // 途中和と逆符号を優先する。同符号を足すときは、残りもすべて同符号。
    std::int64_t cost = 0;
    std::size_t begin = 0;
    while (begin < selected)
    {
        const auto id = cost < 0 ? ids[--selected] : ids[begin++];
        const auto w = edges[id].weight;
        if (w < 0 ? cost < std::numeric_limits<std::int64_t>::min() - w
                  : cost > std::numeric_limits<std::int64_t>::max() - w)
        {
            throw std::overflow_error("tree packing: cost does not fit int64_t");
        }
        cost += w;
    }
    return packing.result(cost);
}
} // namespace detail

inline std::optional<SpanningTreePacking> minimum_cost_spanning_tree_packing(
    int n, std::span<const SpanningTreePackingEdge> edges, int k)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n < 0 || k < 0) throw std::invalid_argument("tree packing: negative size");
#endif
    if (k == 0 || n == 1)
    {
        return SpanningTreePacking{0, std::vector<std::vector<std::size_t>>(k)};
    }
    if (n == 0 || static_cast<std::size_t>(k) > edges.size() / (n - 1)) return std::nullopt;
    return detail::PackSpanningTrees(n, edges, k);
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_MINIMUM_COST_SPANNING_TREE_PACKING_DEFINED
#define SIRKIT_MINIMUM_COST_SPANNING_TREE_PACKING_REFERENCE_SOURCE "../../../Graph/Minimum_Cost_Spanning_Tree_Packing.cpp"
#include SIRKIT_MINIMUM_COST_SPANNING_TREE_PACKING_REFERENCE_SOURCE
#undef SIRKIT_MINIMUM_COST_SPANNING_TREE_PACKING_REFERENCE_SOURCE
#endif

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Edge = sirkit::SpanningTreePackingEdge;
using Weight = std::int64_t;
using sirkit::minimum_cost_spanning_tree_packing;

template<class Exception, class Operation>
void must_throw(Operation operation)
{
    bool caught = false;
    try
    {
        operation();
    }
    catch (const Exception &)
    {
        caught = true;
    }
    assert(caught);
}

// 小さいグラフでは、n-1 辺で全頂点に到達できる集合を列挙し、互いに素な k 組を全探索する。
std::optional<Weight> brute_force(int n, const std::vector<Edge> &edges, int k)
{
    std::vector<std::pair<unsigned, Weight>> trees;
    for (unsigned mask = 1; mask < (1U << edges.size()); ++mask)
    {
        if (std::popcount(mask) != n - 1) continue;
        unsigned reached = 1;
        Weight cost = 0;
        for (int round = 0; round < n - 1; ++round)
        {
            for (unsigned bits = mask; bits; bits &= bits - 1)
            {
                const auto &[x, y, w] = edges[std::countr_zero(bits)];
                const unsigned pair = (1U << x) | (1U << y);
                if (reached & pair) reached |= pair;
                if (!round) cost += w;
            }
        }
        if (std::popcount(reached) == n) trees.emplace_back(mask, cost);
    }

    std::optional<Weight> best;
    const auto search = [&](auto &self, unsigned used, int remaining, std::size_t next, Weight cost) -> void
    {
        if (remaining == 0)
        {
            if (!best || *best > cost) best = cost;
            return;
        }
        for (auto i = next; i < trees.size(); ++i)
        {
            const auto [mask, w] = trees[i];
            if (!(used & mask)) self(self, used | mask, remaining - 1, i + 1, cost + w);
        }
    };
    search(search, 0, k, 0, 0);
    return best;
}

void check(int n, const std::vector<Edge> &edges, int k, std::optional<Weight> expected)
{
    const auto got = minimum_cost_spanning_tree_packing(n, edges, k);
    assert(got.has_value() == expected.has_value());
    if (!got) return;
    assert(got->cost == *expected);
    assert(got->trees.size() == static_cast<std::size_t>(k));
    std::vector<bool> used(edges.size());
    Weight total = 0;
    for (const auto &tree : got->trees)
    {
        assert(tree.size() == static_cast<std::size_t>(n - 1));
        std::vector<int> parents(n);
        std::iota(parents.begin(), parents.end(), 0);
        const auto root = [&](int v)
        {
            while (v != parents[v])
            {
                parents[v] = parents[parents[v]];
                v = parents[v];
            }
            return v;
        };
        for (const auto id : tree)
        {
            assert(id < edges.size() && !used[id]);
            used[id] = true;
            const auto &[u, v, weight] = edges[id];
            const int a = root(u), b = root(v);
            assert(a != b);
            parents[a] = b;
            total += weight;
        }
    }
    assert(total == *expected);
}

void small_graphs()
{
    // 星が唯一の最小全域木。それを削除すると 0 が孤立するが、全 6 辺を配り直せば 2 本作れる。
    const std::vector<Edge> star{{0, 1, 1}, {0, 2, 1}, {0, 3, 1}, {1, 2, 2}, {2, 3, 2}, {3, 1, 2}};
    check(4, star, 1, 3);
    check(4, star, 2, 9);
    // 0 と 4 の間の 3 本目を棄却してから、縮約した頂点を通る交換で 2 本を完成させる。
    auto contracted = star;
    contracted[1].from = 4;
    contracted.insert(contracted.begin(), 3, {0, 4, -3});
    check(5, contracted, 2, brute_force(5, contracted, 2));

    // K4 の各辺を「なし・負・正」の 3 通りに変える。
    for (int code = 0; code < 729; ++code)
    {
        std::vector<Edge> edges;
        int state = code;
        for (auto [x, y, w] : star)
        {
            if (state % 3) edges.push_back({x, y, state % 3 == 1 ? -w : w});
            state /= 3;
        }
        for (int k = 1; k <= 2; ++k) check(4, edges, k, brute_force(4, edges, k));
    }

    std::mt19937 rng(982451653);
    for (int trial = 0; trial < 2500; ++trial)
    {
        const int n = 2 + static_cast<int>(rng() % 5), k = 1 + static_cast<int>(rng() % 3);
        std::vector<Edge> edges(5 + rng() % 7);
        for (auto &[u, v, weight] : edges)
        {
            u = static_cast<int>(rng() % n);
            v = static_cast<int>(rng() % n);
            weight = static_cast<int>(rng() % 9) - 4;
        }
        check(n, edges, k, brute_force(n, edges, k));
    }
}

void boundary_cases()
{
    check(0, {}, 0, 0);
    check(0, {}, 1, std::nullopt);
    check(1, {{0, 0, -1}}, 3, 0);
    check(2, {{0, 1, 7}}, 0, 0);
    check(2, {{0, 0, 3}, {1, 0, 1}}, 2, std::nullopt);
    check(2, {{0, 1, -1}, {1, 0, -2}, {0, 1, -3}}, 2, -5);
    check(3, {{0, 1, 0}}, std::numeric_limits<int>::max(), std::nullopt);

    constexpr auto low = std::numeric_limits<Weight>::min(), high = std::numeric_limits<Weight>::max();
    check(2, {{0, 1, low}}, 1, low);
    check(2, {{0, 1, high}}, 1, high);
    check(3, {{0, 1, high}, {1, 0, high}, {0, 1, low}, {0, 1, low}}, 2, std::nullopt);
    // 挿入順に足せばあふれる。最終結果だけで範囲を判定する。
    const std::vector<Edge> cancel{{0, 1, low}, {0, 1, low}, {0, 1, high}, {0, 1, high}};
    const auto pack = minimum_cost_spanning_tree_packing(2, cancel, 4);
    assert(pack && pack->cost == -2);
    for (const Weight w : {low, high})
    {
        const std::vector<Edge> edges{{0, 1, w}, {0, 1, w}};
        must_throw<std::overflow_error>([&] { minimum_cost_spanning_tree_packing(2, edges, 2); });
    }
#ifndef SKIP_RUNTIME_CHECKS
    must_throw<std::invalid_argument>([] { minimum_cost_spanning_tree_packing(-1, {}, 0); });
    must_throw<std::invalid_argument>([] { minimum_cost_spanning_tree_packing(0, {}, -1); });
    for (const auto &edge : std::vector<Edge>{{-1, 1, 0}, {2, 0, 0}, {1, -1, 0}, {0, 2, 0}})
    {
        must_throw<std::out_of_range>([&] { minimum_cost_spanning_tree_packing(2, {&edge, 1}, 1); });
    }
#endif
}

void large_graphs()
{
    // 同じ道を 3 回入れ、最後の頂点への辺は 2 本。辺数が十分でも橋に相当するカットで失敗する。
    constexpr int n = 50000, k = 3;
    std::vector<Edge> path;
    for (int j = 0; j < k; ++j)
    {
        for (int i = 1; i < n - 1; ++i) path.push_back({i - 1, i, 0});
    }
    for (int i = n - 2; i > 0; --i) path.push_back({0, i, 1});
    for (int j = 0; j < k - 1; ++j) path.push_back({n - 2, n - 1, 2});
    check(n, path, k, std::nullopt);
    path.push_back({n - 1, 0, 3});
    check(n, path, k, 7);

    // 5 本のランダムな木を混ぜる。全辺を使う必要があるので、費用は分割方法によらない。
    std::mt19937 rng(15485863);
    std::vector<Edge> trees;
    Weight sum = 0;
    for (int j = 0; j < 5; ++j)
    {
        for (int i = 1; i < 500; ++i)
        {
            const int w = static_cast<int>(rng() % 100) - 50;
            trees.push_back({i, static_cast<int>(rng() % i), w});
            sum += w;
        }
    }
    std::shuffle(trees.begin(), trees.end(), rng);
    check(500, trees, 5, sum);
}
} // namespace

int main()
{
    small_graphs();
    boundary_cases();
    large_graphs();
}
