#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 07e0db4745addb381025e2039d934d0561e83648888c7b057ba198955be11c0d
// Verify: https://atcoder.jp/contests/ttpc2022/tasks/ttpc2022_h
// Submission: https://atcoder.jp/contests/ttpc2022/submissions/81632800

// Library: Graph/Reachability_Chain_Cover.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（到達可能な成分をつなぐ考え方）: https://atcoder.jp/contests/ttpc2022/editorial/5121
// 参考（最短増加路の探索）: https://doi.org/10.1137/0202019
// 参考（スプレー木による動的木）: https://www.cs.cmu.edu/~sleator/papers/Self-Adjusting.htm
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/reachability_chain_cover.md
//
// API一覧
// minimum_reachability_chain_cover(n,edges): 有向グラフを最少個の到達可能性チェーンに分割する。
//   0始まりの辺(from,to)を受け、チェーンごとの頂点列を返す。先の頂点から後の頂点へ到達できる。
//   到達経路は別チェーンの頂点も通れる。自己ループ・多重辺・有向閉路可。
// minimum_reachability_chain_count(n,edges): チェーンを復元せず最少本数を返す。
// maximum_reachability_antichain(n,edges): 異なる2頂点間でどちら向きにも到達できない最大の頂点集合を返す。
// reachability_chain_certificate(n,edges): 最小被覆chainsと同じ大きさの最大反鎖antichainを一度に求める。
// 頂点数n、辺数m、強連結成分数c、縮約後の異なる辺数a。空グラフでは0本、反鎖も空。
// どの操作もO(n+m+1+(c+a)√c log(c+1))時間、O(n+m+1)領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SCC_DETAIL_DEFINED
#define SIRKIT_SCC_DETAIL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
// 既存CSR用の次数配列を調べる。通常のm!=nでは呼ばれない。
template<class Index>
#if defined(__GNUC__) || defined(__clang__)
[[gnu::noinline]]
#endif
inline bool outdegrees_all_one(const std::vector<Index>& degree) {
    for(auto it=degree.begin()+1;it!=degree.end();++it)if(*it!=1)return false;
    return true;
}

// 出次数が全て1なら、閉路と流入木を反復的に分解する。
#if defined(__GNUC__) || defined(__clang__)
[[gnu::noinline]]
#endif
inline std::pair<int,std::vector<int>> functional_component_ids(
        int n,const std::vector<std::pair<int,int>>& edges) {
    constexpr int on_path=std::numeric_limits<int>::min();
    // ~vは[-n,-1]なので、n<=INT_MAXではon_pathと衝突しない。
    std::vector<int> ids(n);
    for(auto [u,v]:edges)ids[u]=~v;
    auto path=std::make_unique_for_overwrite<int[]>(n);
    int top=0,count=0;
    for(int root=0;root<n;++root) {
        if(ids[root]>=0)continue;
        int v=root,state;
        while((state=ids[v])<0&&state!=on_path) {
            ids[v]=on_path;path[top++]=v;v=~state;
        }
        if(state==on_path) {
            int member;
            do{member=path[--top];ids[member]=count;}while(member!=v);
            ++count;
        }
        while(top!=0)ids[path[--top]]=count++;
    }
    for(auto& id:ids)id=count-1-id;
    return {count,std::move(ids)};
}

// Indexは総辺数を表現できる符号なし型。
template<class Index>
inline std::pair<int, std::vector<int>> directed_component_ids_index(
        int n, const std::vector<std::pair<int, int>>& edges) {
    std::vector<Index> begin(static_cast<std::size_t>(n) + 1);
    for (auto [u, v] : edges) { (void)v; ++begin[static_cast<std::size_t>(u) + 1]; }
    if(edges.size()==static_cast<std::size_t>(n) && outdegrees_all_one(begin))
        return functional_component_ids(n,edges);
    for (int v = 0; v < n; ++v) begin[v + 1] += begin[v];
    std::vector<Index> next(begin.begin() + 1, begin.end());
    // CSRの全要素へ書き込んでから参照するため、先行初期化は不要。
    auto destination = std::make_unique_for_overwrite<int[]>(edges.size());
    // 辺順を保って逆向きに埋め、走査位置の再初期化を省く。
    for (auto it = edges.rbegin(); it != edges.rend(); ++it)
        destination[--next[it->first]] = it->second;
    // idsは中断中のlow-linkの退避先を兼ね、確定時に成分番号を書く。
    std::vector<int> entered(n, -1), ids(n), dfs, pending;
    dfs.reserve(n); pending.reserve(n);
    int clock = 0, count = 0;
    for (int root = 0; root < n; ++root) {
        if (entered[root] != -1) continue;
        int v = root;
        Index cursor = next[v], end = begin[v + 1];
        // 出辺0の頂点は即確定し、DFS番号の割当ても省く。
        if (cursor == end) {
            entered[v] = n; ids[v] = count++;
            continue;
        }
        int low = entered[v] = clock++;
        pending.push_back(v);
        for (;;) {
            if (cursor != end) {
                const int u = destination[cursor++];
                if (entered[u] == -1) {
                    const Index child_cursor = next[u], child_end = begin[u + 1];
                    if (child_cursor == child_end) {
                        entered[u] = n; ids[u] = count++;
                        continue;
                    }
                    // 子へ降りるときだけ、親の走査位置とlow-linkを退避する。
                    next[v] = cursor;
                    ids[v] = low;
                    dfs.push_back(v);
                    v = u;
                    low = entered[v] = clock++;
                    cursor = child_cursor; end = child_end;
                    pending.push_back(v);
                } else low = std::min(low, entered[u]);
                continue;
            }
            // 成分番号への上書き後も親へ渡せるよう、low-linkを退避する。
            const int child_low = low;
            if (child_low == entered[v]) {
                for (;;) {
                    const int u = pending.back(); pending.pop_back();
                    entered[u] = n; ids[u] = count;
                    if (u == v) break;
                }
                ++count;
            }
            if (dfs.empty()) break;
            v = dfs.back(); dfs.pop_back();
            low = std::min(ids[v], child_low);
            cursor = next[v]; end = begin[v + 1];
        }
    }
    for (auto& id : ids) id = count - 1 - id;
    return {count, std::move(ids)};
}
template<std::uint32_t kCompactEdgeLimit = std::numeric_limits<std::uint32_t>::max()>
inline std::pair<int, std::vector<int>> directed_component_ids(
        int n, const std::vector<std::pair<int, int>>& edges) {
    // 無辺では各頂点が1成分。従来と同じ逆番号で返す。
    if (edges.empty()) {
        std::vector<int> ids(n);
        for (int v = 0; v < n; ++v) ids[v] = n - 1 - v;
        return {n, std::move(ids)};
    }
    // 辺数が収まる場合だけCSRの添字を32bitにする。
    if (edges.size() <= kCompactEdgeLimit)
        return directed_component_ids_index<std::uint32_t>(n, edges);
    return directed_component_ids_index<std::size_t>(n, edges);
}

inline int SccVertexCount(std::size_t vertices) {
    if (vertices > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        throw std::length_error("SCC: too many vertices");
    return static_cast<int>(vertices);
}
}
#endif

#ifndef SIRKIT_REACHABILITY_CHAIN_COVER_DEFINED
#define SIRKIT_REACHABILITY_CHAIN_COVER_DEFINED

namespace detail
{
struct ChainDag
{
    std::vector<std::size_t> begin;
    std::vector<int> to;
    // 入次数が0なら -1、2以上なら -2、1なら唯一の前の成分を持つ。
    std::vector<int> sole_predecessor;

    ChainDag(int c, std::span<const std::pair<int, int>> edges, const std::vector<int> &id)
        : begin(static_cast<std::size_t>(c) + 1)
    {
        for (const auto &[u, v] : edges)
        {
            if (id[u] != id[v])
            {
                ++begin[id[u] + 1];
            }
        }
        for (int i = 0; i < c; ++i)
        {
            begin[i + 1] += begin[i];
        }
        to.resize(begin.back());
        auto fill = begin;
        for (const auto &[u, v] : edges)
        {
            if (id[u] != id[v])
            {
                to[fill[id[u]]++] = id[v];
            }
        }
        // 強連結成分の番号はトポロジカル順。行ごとに重複する辺を詰める。
        std::vector<int> last(c, -1);
        sole_predecessor.assign(c, -1);
        std::size_t written = 0;
        for (int i = 0; i < c; ++i)
        {
            auto j = begin[i];
            begin[i] = written;
            for (; j < begin[i + 1]; ++j)
            {
                const int v = to[j];
                if (last[v] != i)
                {
                    last[v] = i;
                    sole_predecessor[v] = sole_predecessor[v] == -1 ? i : -2;
                    to[written++] = v;
                }
            }
        }
        begin[c] = written;
    }
};

// 同じ層の中継点は何度通ってもよい。各点は、先に進める間は同じ行き先を使う。
// 複数の探索が共有する区間を Link-Cut Tree でまとめてたどる。
class ChainTargets
{
    struct Node
    {
        int child[2] = {-1, -1};
        int parent = -1;
        bool available = true;
        bool dead = false;
        std::size_t cursor = 0;
    };
    std::vector<Node> node_;
    std::vector<int> representative_;
    const ChainDag &dag_;
    const std::vector<int> &layer_;

    bool auxiliary_root(int x) const
    {
        int p = node_[x].parent;
        return p == -1 || (node_[p].child[0] != x && node_[p].child[1] != x);
    }

    bool exposed_root(int x) const
    {
        return node_[x].parent == -1 && node_[x].child[0] == -1;
    }

    void rotate(int x)
    {
        int p = node_[x].parent, g = node_[p].parent;
        int dir = node_[p].child[1] == x;
        int z = node_[x].child[dir ^ 1];
        if (!auxiliary_root(p))
        {
            node_[g].child[node_[g].child[1] == p] = x;
        }
        node_[x].parent = g;
        node_[p].parent = x;
        node_[x].child[dir ^ 1] = p;
        node_[p].child[dir] = z;
        if (z != -1)
        {
            node_[z].parent = p;
        }
    }

    void splay(int x)
    {
        while (!auxiliary_root(x))
        {
            int p = node_[x].parent;
            if (!auxiliary_root(p))
            {
                int g = node_[p].parent;
                rotate((node_[g].child[1] == p) == (node_[p].child[1] == x) ? p : x);
            }
            rotate(x);
        }
    }

    // 根は固定し、経路に値は持たない。右の子を外しても親へのリンクは残す。
    void expose(int x)
    {
        int tail = -1;
        for (int u = x; u != -1; u = node_[u].parent)
        {
            splay(u);
            node_[u].child[1] = tail;
            tail = u;
        }
        splay(x);
    }

    int destination(int x)
    {
        expose(x);
        while (node_[x].child[0] != -1)
        {
            x = node_[x].child[0];
        }
        splay(x);
        return x;
    }

public:
    ChainTargets(const ChainDag &adj, const std::vector<int> &dist, int last,
                 const std::vector<int> &previous)
        : node_(dist.size()), representative_(dist.size()), dag_(adj), layer_(dist)
    {
        for (int i = static_cast<int>(node_.size()); i-- > 0;)
        {
            representative_[i] = i;
            node_[i].cursor = dag_.begin[i];
            if (layer_[i] != last || previous[i] < 0)
            {
                continue;
            }
            // 最終層で対応済みの右頂点は中継にしか使えない。
            // どの枝をたどっても同じ先に出るなら、そこまで飛ばす。
            node_[i].available = false;
            int unique = -1;
            for (auto j = dag_.begin[i]; j < dag_.begin[i + 1]; ++j)
            {
                int v = dag_.to[j];
                if (layer_[v] != last || representative_[v] == -1)
                {
                    continue;
                }
                if (unique != -1 && unique != representative_[v])
                {
                    unique = i;
                    break;
                }
                unique = representative_[v];
            }
            representative_[i] = unique;
        }
    }

    int take(int x)
    {
        x = representative_[x];
        if (x == -1)
        {
            return -1;
        }
        if (node_[x].available)
        {
            node_[x].available = false;
            return x;
        }
        if (node_[x].dead || dag_.begin[x] == dag_.begin[x + 1])
        {
            return -1;
        }
        for (;;)
        {
            int v = exposed_root(x) ? x : destination(x);
            auto &t = node_[v];
            if (t.available)
            {
                t.available = false;
                return v;
            }
            // 使った終点も、その先へ進むときは中継点として使える。
            auto stop = dag_.begin[v + 1];
            while (t.cursor < stop)
            {
                int u = representative_[dag_.to[t.cursor++]];
                if (u < 0 || layer_[u] != layer_[v] || node_[u].dead)
                {
                    continue;
                }
                if (!exposed_root(u))
                {
                    expose(u);
                }
                t.parent = u;
                break;
            }
            if (t.parent != -1)
            {
                continue;
            }
            t.dead = true;
            if (v == x)
            {
                return -1;
            }
            // 根 v へ来た経路の残りは右部分木にある。
            // この経路の最後の1辺だけを切り、ほかの入口からの辺は残す。
            node_[t.child[1]].parent = -1;
            t.child[1] = -1;
        }
    }
};

struct ChainCoverMatching
{
    int width;
    std::vector<int> id, next, previous, layer;

    // 1組の対応で、長さ1以上の経路をたどれる。左の同じ層から出発し、
    // 直接の隣から到達できる右頂点をすべて集めてから次の層へ進む。
    int levels(const ChainDag &dag)
    {
        int c = static_cast<int>(next.size());
        layer.assign(c, -1);
        std::vector<int> queue;
        queue.reserve(next.size());
        auto spread = [&](int u, int d)
        {
            for (auto j = dag.begin[u]; j < dag.begin[u + 1]; ++j)
            {
                int v = dag.to[j];
                if (layer[v] == -1)
                {
                    layer[v] = d;
                    queue.push_back(v);
                }
            }
        };
        for (int i = 0; i < c; ++i)
        {
            if (next[i] == -1)
            {
                spread(i, 0);
            }
        }
        std::size_t head = 0;
        for (int d = 0; head < queue.size(); ++d)
        {
            bool found = false;
            for (auto i = head; i < queue.size(); ++i)
            {
                int v = queue[i];
                found |= previous[v] == -1;
                spread(v, d);
            }
            if (found)
            {
                return d;
            }
            const auto end = queue.size();
            while (head < end)
            {
                spread(previous[queue[head++]], d + 1);
            }
        }
        return -1;
    }

    // 各周で右の終点は1度だけ試す。失敗ならその先は行き止まり、
    // 成功なら同じ終点はその周の別の増加路に使えない。
    template <class Take>
    void augment(const ChainDag &dag, int last, Take take)
    {
        struct Step
        {
            int from;
            std::size_t cursor;
        };
        std::vector<Step> path;
        path.reserve(static_cast<std::size_t>(last) + 1);
        for (int start = 0; start < static_cast<int>(next.size()); ++start)
        {
            if (next[start] != -1 || dag.begin[start] == dag.begin[start + 1])
            {
                continue;
            }
            path.push_back({start, dag.begin[start]});
            while (!path.empty())
            {
                auto &[u, pos] = path.back();
                int v = -1;
                while (pos < dag.begin[u + 1])
                {
                    int x = dag.to[pos];
                    v = take(x, static_cast<int>(path.size()) - 1);
                    if (v != -1)
                    {
                        break;
                    }
                    ++pos;
                }
                if (v == -1)
                {
                    path.pop_back();
                }
                else if (previous[v] != -1)
                {
                    int t = previous[v];
                    path.push_back({t, dag.begin[t]});
                }
                else
                {
                    while (!path.empty())
                    {
                        int t = path.back().from;
                        previous[v] = t;
                        v = std::exchange(next[t], v);
                        path.pop_back();
                    }
                    --width;
                }
            }
        }
    }

    // 右頂点から中継辺を進むか、今の相手に戻って別の辺を進む。
    // ここではどちらも1手と数え、短い増加路を先に探す。
    void refine_matching(const ChainDag &dag)
    {
        constexpr int kHorizon = 64;
        constexpr int kRounds = 12;
        const int c = static_cast<int>(next.size());
        std::vector<std::size_t> begin(next.size() + 1);
        for (std::size_t i = 0; i < dag.begin.back(); ++i)
        {
            ++begin[dag.to[i]];
        }
        for (int i = 0; i < c; ++i)
        {
            begin[i + 1] += begin[i];
        }
        std::vector<int> pred(begin.back());
        for (int i = 0; i < c; ++i)
        {
            for (auto j = dag.begin[i]; j < dag.begin[i + 1]; ++j)
            {
                pred[--begin[dag.to[j]]] = i;
            }
        }

        std::vector<int> queue;
        queue.reserve(next.size());
        std::vector<unsigned char> distance;
        struct Step
        {
            int right;
            bool reassign;
        };
        std::vector<Step> path;
        for (int round = 0; round < kRounds; ++round)
        {
            // 未対応の右頂点から、逆向きに手数を振り直す。
            distance.assign(next.size(), kHorizon);
            queue.clear();
            for (int i = 0; i < c; ++i)
            {
                if (previous[i] == -1)
                {
                    distance[i] = 0;
                    queue.push_back(i);
                }
            }
            for (std::size_t j = 0; j < queue.size(); ++j)
            {
                int v = queue[j], d = distance[v] + 1;
                if (d == kHorizon)
                {
                    break;
                }
                for (auto p = begin[v]; p < begin[v + 1]; ++p)
                {
                    int u = pred[p], w = next[u];
                    if (distance[u] == kHorizon)
                    {
                        distance[u] = static_cast<unsigned char>(d);
                        queue.push_back(u);
                    }
                    if (w != -1 && distance[w] == kHorizon)
                    {
                        distance[w] = static_cast<unsigned char>(d);
                        queue.push_back(w);
                    }
                }
            }

            // 増加路が完成したときだけ対応を変える。
            // 次数の大きい点を何度も走査しないように、調べる辺の延べ数を制限する。
            std::size_t budget = 2 * (dag.begin.back() + next.size());
            auto best = [&](int u, int &cost, int &x)
            {
                auto len = dag.begin[u + 1] - dag.begin[u];
                budget -= std::min(budget, len);
                for (auto j = dag.begin[u]; j < dag.begin[u + 1]; ++j)
                {
                    int v = dag.to[j];
                    if (distance[v] < cost)
                    {
                        cost = distance[v];
                        x = v;
                    }
                }
            };
            path.clear();
            for (int start = 0; start < c && budget != 0; ++start)
            {
                if (next[start] != -1)
                {
                    continue;
                }
                int x = -1, cost = kHorizon;
                best(start, cost, x);
                while (x != -1 && budget != 0)
                {
                    if (previous[x] == -1)
                    {
                        for (auto it = path.rbegin(); it != path.rend(); ++it)
                        {
                            if (it->reassign)
                            {
                                int u = previous[it->right];
                                next[u] = x;
                                previous[x] = u;
                                x = it->right;
                            }
                        }
                        next[start] = x;
                        previous[x] = start;
                        path.clear();
                        --width;
                        break;
                    }
                    int y = -1, d = kHorizon;
                    best(previous[x], d, y);
                    const int via_mate = y;
                    best(x, d, y);
                    if (d < distance[x])
                    {
                        // 手数が必ず減る方向だけに進む。中継の場合は左の相手を変更しない。
                        path.push_back({x, via_mate == y});
                        x = y;
                    }
                    else
                    {
                        distance[x] = static_cast<unsigned char>(std::min(kHorizon, d + 1));
                        if (!path.empty())
                        {
                            x = path.back().right;
                            path.pop_back();
                        }
                        else
                        {
                            x = -1;
                            cost = kHorizon;
                            best(start, cost, x);
                        }
                    }
                }
            }
            if (budget != 0)
            {
                break;
            }
        }
    }

    void seed(const ChainDag &dag)
    {
        const int c = static_cast<int>(next.size());
        // まず直接の候補が1個の端点を優先する。この対応も後から変更できる。
        const auto match = [&](int i, int v)
        {
            if (previous[v] == -1 && next[i] == -1)
            {
                next[i] = v;
                previous[v] = i;
                --width;
            }
        };
        for (int i = 0; i < c; ++i)
        {
            if (dag.begin[i] + 1 == dag.begin[i + 1])
            {
                match(i, dag.to[dag.begin[i]]);
            }
        }
        for (int i = 0; i < c; ++i)
        {
            if (dag.sole_predecessor[i] >= 0)
            {
                match(dag.sole_predecessor[i], i);
            }
        }
        for (int i = c; i-- > 0;)
        {
            if (next[i] != -1)
            {
                continue;
            }
            for (auto j = dag.begin[i]; j < dag.begin[i + 1]; ++j)
            {
                int v = dag.to[j];
                if (previous[v] == -1)
                {
                    next[i] = v;
                    previous[v] = i;
                    --width;
                    break;
                }
            }
        }
        {
            // 直接の辺を1巡し、長さの異なる増加路も一緒に処理する。
            std::vector<unsigned char> used(c);
            augment(dag, 0,
                    [&](int x, int)
                    {
                        return std::exchange(used[x], 1) ? -1 : x;
                    });
        }
    }

    ChainCoverMatching(int n, std::span<const std::pair<int, int>> edges)
    {
        if (n < 0)
        {
            throw std::length_error("chain cover: negative size");
        }
        bool forward = true, back = true;
        for (const auto &[u, v] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (u < 0 || u >= n || v < 0 || v >= n)
            {
                throw std::out_of_range("chain cover: vertex");
            }
#endif
            forward &= u <= v;
            back &= u >= v;
        }
        int c = n;
        if (forward || back)
        {
            id.resize(n);
            for (int i = 0; i < n; ++i)
            {
                id[i] = forward ? i : n - 1 - i;
            }
        }
        else
        {
            auto parts = directed_component_ids(n, {edges.begin(), edges.end()});
            c = parts.first;
            id = std::move(parts.second);
        }
        next.assign(c, -1);
        previous.assign(c, -1);
        width = c;
        if (c <= 1)
        {
            layer.assign(c, -1);
            return;
        }
        ChainDag dag(c, edges, id);
        seed(dag);
        bool refined = false;
        for (;;)
        {
            int last = levels(dag);
            if (last < 0)
            {
                break;
            }
            // 未対応の端点どうしが到達可能なら、先にまとめてつなぐ。
            // その後、回数を限って短い組み替えを試し、層を計算し直す。
            if (!refined && last > 0)
            {
                refined = true;
                refine_matching(dag);
                continue;
            }
            ChainTargets targets(dag, layer, last, previous);
            augment(dag, last,
                    [&](int x, int depth)
                    {
                        return layer[x] == depth ? targets.take(x) : -1;
                    });
        }
    }

    std::vector<std::vector<int>> chains() const
    {
        int c = static_cast<int>(next.size());
        if (c == 1)
        {
            std::vector<std::vector<int>> only(1);
            only.front().resize(id.size());
            for (int v = 0; v < static_cast<int>(id.size()); ++v)
            {
                only.front()[v] = v;
            }
            return only;
        }
        std::vector<int> head(c, -1), sibling(id.size());
        for (int v = static_cast<int>(id.size()); v-- > 0;)
        {
            sibling[v] = std::exchange(head[id[v]], v);
        }
        std::vector<std::vector<int>> result;
        result.reserve(width);
        for (int i = 0; i < c; ++i)
        {
            if (previous[i] != -1)
            {
                continue;
            }
            auto &chain = result.emplace_back();
            if (width == 1)
            {
                chain.reserve(id.size());
            }
            for (int j = i; j != -1; j = next[j])
            {
                for (int v = head[j]; v != -1; v = sibling[v])
                {
                    chain.push_back(v);
                }
            }
        }
        return result;
    }

    // 最後の探索で左側だけに到達した成分を選ぶ。
    std::vector<int> antichain() const
    {
        std::vector<int> rep(next.size());
        for (int v = 0; v < static_cast<int>(id.size()); ++v)
        {
            rep[id[v]] = v;
        }
        std::vector<int> out;
        out.reserve(width);
        for (int i = 0; i < static_cast<int>(next.size()); ++i)
        {
            if (layer[i] == -1 && (next[i] == -1 || layer[next[i]] != -1))
            {
                out.push_back(rep[i]);
            }
        }
        return out;
    }
};
} // namespace detail

inline std::vector<std::vector<int>> minimum_reachability_chain_cover(
    int n, std::span<const std::pair<int, int>> edges)
{
    return detail::ChainCoverMatching(n, edges).chains();
}

inline int minimum_reachability_chain_count(int n, std::span<const std::pair<int, int>> edges)
{
    return detail::ChainCoverMatching(n, edges).width;
}

inline std::vector<int> maximum_reachability_antichain(int n, std::span<const std::pair<int, int>> edges)
{
    return detail::ChainCoverMatching(n, edges).antichain();
}

struct ReachabilityChainCertificate
{
    std::vector<std::vector<int>> chains;
    std::vector<int> antichain;
};

inline ReachabilityChainCertificate reachability_chain_certificate(int n,
                                                                   std::span<const std::pair<int, int>> edges)
{
    const detail::ChainCoverMatching matching(n, edges);
    return {matching.chains(), matching.antichain()};
}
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


#include <utility>
#include <vector>

int main()
{
    int n{}, m{};
    verify_in >> n >> m;
    std::vector<std::pair<int, int>> edges(m);
    for (auto &[u, v] : edges)
    {
        verify_in >> u >> v;
        --u;
        --v;
    }
    const auto chains = sirkit::minimum_reachability_chain_cover(n, edges);
    std::vector<int> color(n);
    for (std::size_t index = 0; index < chains.size(); ++index)
    {
        for (const int vertex : chains[index])
        {
            color[vertex] = static_cast<int>(index + 1);
        }
    }
    for (int i = 0; i < n; ++i)
    {
        verify_out << color[i] << (i + 1 == n ? '\n' : ' ');
    }
}
