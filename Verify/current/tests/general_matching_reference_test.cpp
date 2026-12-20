// SPDX-License-Identifier: CC0-1.0
namespace sirkit {}
using namespace sirkit;
#ifndef SIRKIT_GENERAL_MATCHING_SOURCE
#define SIRKIT_GENERAL_MATCHING_SOURCE "../../../Graph/General_Matching.cpp"
#endif
#include SIRKIT_GENERAL_MATCHING_SOURCE
#include <bit>
#include <cstdlib>
#include <iostream>
#include <random>
static std::uint64_t checks = 0;
void require(bool value) { ++checks; if (!value) { std::cerr << "GeneralMatching check=" << checks << '\n'; std::abort(); } }
template<class F> void rejected(F f) { bool caught=false; try { f(); } catch(const std::exception&) { caught=true; } require(caught); }
template<class T> std::vector<T> saved(std::span<const T> a) { return {a.begin(),a.end()}; }
int optimum(const GeneralMatching& graph) {
    const auto n=static_cast<unsigned>(graph.size()); require(n<=18);
    std::vector<std::uint32_t> neighbors(n);
    for(const auto& [u,v]:graph.edges()) {neighbors[static_cast<std::size_t>(u)]|=std::uint32_t{1}<<v;neighbors[static_cast<std::size_t>(v)]|=std::uint32_t{1}<<u;}
    std::vector<std::uint8_t> dp(std::size_t{1}<<n);
    for(std::uint32_t mask=1;mask<dp.size();++mask) {
        const auto u=std::countr_zero(mask);const auto remaining=mask^(std::uint32_t{1}<<u);auto answer=dp[remaining];
        for(auto candidates=remaining&neighbors[static_cast<std::size_t>(u)];candidates;candidates&=candidates-1) {
            const auto bit=candidates&(~candidates+1);answer=std::max(answer,static_cast<std::uint8_t>(1+dp[remaining^bit]));
        }
        dp[mask]=answer;
    }
    return dp.back();
}
void valid(const GeneralMatching& graph) {
    std::int32_t matched=0;auto pairs=graph.pairs();std::vector<bool> used(static_cast<std::size_t>(graph.size()));
    require(pairs.size()==static_cast<std::size_t>(graph.matching_size()));
    std::int32_t last=-1;
    for(const auto& [u,v]:pairs) {require(u<v&&last<u);last=u;require(!used[static_cast<std::size_t>(u)]&&!used[static_cast<std::size_t>(v)]);used[static_cast<std::size_t>(u)]=used[static_cast<std::size_t>(v)]=true;}
    for(std::int32_t u=0;u<graph.size();++u) {
        const auto v=graph.mate(u);require(graph.partners()[static_cast<std::size_t>(u)]==v);
        if(v==-1)continue;
        require(v>=0&&v<graph.size()&&v!=u&&graph.mate(v)==u);++matched;
        bool edge=false;for(const auto& [a,b]:graph.edges())if((a==u&&b==v)||(a==v&&b==u)){edge=true;break;}require(edge);
    }
    require(matched==2*graph.matching_size());require(graph.is_perfect()==(matched==graph.size()));
}
void solved(GeneralMatching& graph) {
    const auto want=optimum(graph),before=graph.matching_size();const auto* pointer=graph.partners().data();const auto result=graph.solve();
    require(result>=before&&result==want&&graph.is_maximum());require(pointer==graph.partners().data());valid(graph);
    const auto previous=saved(graph.partners());require(graph.solve()==want&&saved(graph.partners())==previous);
}
void exhaustive() {
    for(std::int32_t n=0;n<=6;++n) {
        std::vector<std::pair<std::int32_t,std::int32_t>> possible;
        for(std::int32_t u=0;u<n;++u)for(std::int32_t v=u+1;v<n;++v)possible.emplace_back(u,v);
        for(std::uint32_t mask=0;mask<(std::uint32_t{1}<<possible.size());++mask) {
            GeneralMatching graph(n);
            for(std::size_t i=0;i<possible.size();++i)if(mask&(std::uint32_t{1}<<i))graph.add_edge(possible[i].first,possible[i].second);
            solved(graph);
            if(n&&mask%31==0){const auto before=graph.edge_count();graph.add_edge(0,0);require(graph.is_maximum()&&graph.edge_count()==before);}
        }
    }
}
void random_and_blossoms() {
    std::mt19937_64 random(4551637575ULL);
    for(int trial=0;trial<280;++trial) {
        const auto n=static_cast<std::int32_t>(random()%19);GeneralMatching graph(n);std::vector<std::int32_t> permutation(static_cast<std::size_t>(n));std::iota(permutation.begin(),permutation.end(),std::int32_t{0});std::shuffle(permutation.begin(),permutation.end(),random);
        if(n)for(int i=0;i<45;++i) {
            const auto u=permutation[static_cast<std::size_t>(random()%static_cast<std::uint64_t>(n))],v=permutation[static_cast<std::size_t>(random()%static_cast<std::uint64_t>(n))];graph.add_edge(u,v);
            if(i%11==0)solved(graph);
            if(i%9==0)graph.add_edge(v,u);
            valid(graph);
        }
        solved(graph);graph.clear_matching();require(graph.matching_size()==0);solved(graph);
    }
    // 奇数環を段階的に連結し、各時点で再計算DPと照合。辺順/ラベルを変えて縮約形を変える。
    const std::vector<std::pair<std::int32_t,std::int32_t>> edges{{0,1},{1,2},{2,0},{2,3},{3,4},{4,5},{5,6},{6,2},{4,7},{7,8},{8,9},{9,10},{10,4},{1,11},{11,12},{12,13},{13,14},{14,1},{6,15},{15,16},{16,17},{17,8}};
    for(int round=0;round<32;++round) {
        std::vector<std::int32_t> p(18);std::iota(p.begin(),p.end(),std::int32_t{0});std::shuffle(p.begin(),p.end(),random);auto shuffled=edges;std::shuffle(shuffled.begin(),shuffled.end(),random);GeneralMatching graph(18);
        for(std::size_t i=0;i<shuffled.size();++i) {const auto& [u,v]=shuffled[i];graph.add_edge(p[static_cast<std::size_t>(u)],p[static_cast<std::size_t>(v)]);if(i%5==0)solved(graph);}solved(graph);
    }
}
void ownership() {
    GeneralMatching graph(7);graph.reserve_edges(24);for(auto [u,v]:std::vector<std::pair<int,int>>{{0,1},{1,2},{2,0},{2,3},{3,4},{4,5},{5,6}})graph.add_edge(u,v);solved(graph);
    const auto partners=saved(graph.partners());const auto edges=saved(graph.edges());GeneralMatching copy(graph);copy.add_edge(0,6);solved(copy);require(saved(graph.partners())==partners&&saved(graph.edges())==edges);
    copy=graph;auto* self=&copy;copy=*self;copy=std::move(*self);require(saved(copy.partners())==partners);
    GeneralMatching moved(std::move(copy));require(copy.empty()&&copy.is_maximum()&&copy.is_perfect()&&copy.edge_count()==0&&copy.matching_size()==0);
    copy=std::move(moved);require(moved.empty()&&moved.is_perfect());swap(copy,moved);require(copy.empty());moved.clear_edges();require(moved.size()==7&&moved.edge_count()==0&&moved.is_maximum());moved.reset(3);require(moved.size()==3);moved.clear();require(moved.empty()&&moved.is_perfect());
    GeneralMatching empty;solved(empty);rejected([&]{graph.reserve_edges(std::numeric_limits<std::size_t>::max());});
#ifndef SKIP_RUNTIME_CHECKS
    rejected([&]{GeneralMatching bad(-1);});rejected([&]{graph.add_edge(-1,0);});rejected([&]{graph.add_edge(7,7);});rejected([&]{graph.mate(-1);});rejected([&]{graph.mate(7);});rejected([&]{graph.reset(-2);});require(saved(graph.partners())==partners&&saved(graph.edges())==edges);
#endif
}
void long_path() {
    constexpr std::int32_t n=300000;GeneralMatching graph(n);graph.reserve_edges(static_cast<std::size_t>(n));
    for(std::int32_t i=1;i+1<n;i+=2)graph.add_edge(i,i+1);
    require(graph.solve()==n/2-1);
    for(std::int32_t i=0;i+1<n;i+=2)graph.add_edge(i,i+1);
    require(graph.solve()==n/2&&graph.is_perfect());
    for(std::int32_t i=0;i<n;i+=2)require(graph.mate(i)==i+1&&graph.mate(i+1)==i);
}
void many_odd_cycles() {
    {
        // 全て次数 2。多重辺の両端には三角形の外側に当たる頂点がない。
        GeneralMatching g(8);
        g.add_edge(0, 1);
        g.add_edge(1, 0);
        for (int u : {2, 5}) {
            g.add_edge(u, u + 1);
            g.add_edge(u + 1, u + 2);
            g.add_edge(u + 2, u);
        }
        solved(g);
        require(g.matching_size() == 3);
        g.add_edge(3, 7);
        solved(g);
        require(g.is_perfect());
    }
    // 共通頂点を持つ多数の三角形と最後の葉。全頂点を覆う対応は一意。
    for(const std::int32_t cycles : {257,513})for(const std::int32_t isolated : {0,17}) {
        const auto leaf=2*cycles+1;GeneralMatching graph(leaf+1+isolated);
        for(std::int32_t i=0;i<cycles;++i)graph.add_edge(2*i+1,2*i+2);
        for(std::int32_t i=0;i<cycles;++i){graph.add_edge(0,2*i+1);graph.add_edge(0,2*i+2);}
        graph.add_edge(0,leaf);require(graph.solve()==cycles+1&&graph.is_maximum());
        require(graph.mate(0)==leaf&&graph.mate(leaf)==0);
        for(std::int32_t i=0;i<cycles;++i)require(graph.mate(2*i+1)==2*i+2&&graph.mate(2*i+2)==2*i+1);
        for(auto v=leaf+1;v<graph.size();++v)require(graph.mate(v)==-1);
        require(graph.is_perfect()==(isolated==0));
    }
    GeneralMatching sparse(10001);sparse.add_edge(0,1);require(sparse.solve()==1);
    sparse.add_edge(2,3);require(sparse.solve()==2&&sparse.is_maximum()&&!sparse.is_perfect());
}
void search_tree_transitions() {
    // 大きい奇数成分と小さい奇数成分を並べ、探索木の大小・順序を切り替える。
    for(const std::int32_t cycles : {257,513})for(const bool reversed : {false,true}) {
        constexpr std::int32_t triangles=80;const auto core=2*cycles+1,n=core+3*triangles;
        GeneralMatching graph(n);auto edge=[&](std::int32_t u,std::int32_t v){graph.add_edge(reversed?n-1-u:u,reversed?n-1-v:v);};
        for(std::int32_t i=0;i<cycles;++i)edge(2*i+1,2*i+2);
        for(std::int32_t i=0;i<cycles;++i){edge(0,2*i+1);edge(0,2*i+2);}
        for(auto u=core;u<n;u+=3){edge(u,u+1);edge(u+1,u+2);edge(u+2,u);}
        require(graph.solve()==cycles+triangles&&graph.is_maximum()&&!graph.is_perfect());valid(graph);
        graph.clear_matching();require(graph.solve()==cycles+triangles);valid(graph);
    }
}
void bounded_matching()
{
    GeneralMatching empty;
    require(empty.solve_b({}).empty());
#ifndef SKIP_RUNTIME_CHECKS
    rejected([&] { (void)empty.solve_b(std::vector<std::int32_t>{1}); });
    rejected([&] { (void)GeneralMatching(1).solve_b(std::vector<std::int32_t>{-1}); });
#endif
    constexpr auto limit = std::numeric_limits<std::int32_t>::max();
    require(detail::GeneralMatchingCheckedNodes(limit) == limit);
    rejected([&] { (void)detail::GeneralMatchingCheckedNodes(std::size_t{limit} + 1); });

    GeneralMatching path(5);
    path.add_edge(1, 2);
    path.add_edge(0, 1);
    path.add_edge(1, 0);
    path.add_edge(2, 3);
    path.add_edge(3, 4);
    require((path.solve_b(std::vector<std::int32_t>{1, 1, 1, 1, 0}) == std::vector<std::size_t>{1, 3}));
    GeneralMatching sparse(9);
    sparse.add_edge(1, 2);
    sparse.add_edge(0, 1);
    sparse.add_edge(2, 3);
    require(sparse.solve_b(std::vector<std::int32_t>(9, 1)).size() == 2);
    std::mt19937 rng(41219);
    for (int trial = 0; trial < 3000; ++trial)
    {
        const int n = 2 + static_cast<int>(rng() % 7);
        GeneralMatching graph(n);
        std::vector<std::int32_t> b(n);
        for (auto &v : b)
            v = static_cast<std::int32_t>(rng() % 5);
        for (int i = 0; i < 12; ++i)
            graph.add_edge(static_cast<int>(rng() % n), static_cast<int>(rng() % n));
        graph.solve();
        const auto original = graph.pairs();
        const auto ids = graph.solve_b(b);
        require(graph.is_maximum() && graph.pairs() == original);
        const auto edges = graph.edges();
        std::vector<int> degree(n);
        std::size_t last = 0;
        for (auto id : ids)
        {
            require(id >= last && id < edges.size());
            last = id + 1;
            const auto [u, v] = edges[id];
            require(++degree[u] <= b[u] && ++degree[v] <= b[v]);
        }
        for (unsigned mask = 0; mask < (1U << edges.size()); ++mask)
        {
            if (static_cast<std::size_t>(std::popcount(mask)) <= ids.size())
                continue;
            std::ranges::fill(degree, 0);
            bool feasible = true;
            for (unsigned bits = mask; bits; bits &= bits - 1)
            {
                const auto [u, v] = edges[std::countr_zero(bits)];
                if (++degree[u] > b[u] || ++degree[v] > b[v])
                {
                    feasible = false;
                    break;
                }
            }
            require(!feasible);
        }
    }
}

static void competing_roots() {
    // 全始点が同じ未使用の中継点を先に訪れる。各回で1本ずつしか増えない。
    for (int k : {27, 65, 140}) {
        GeneralMatching graph(4 * k);
        for (int i = 0; i < k; ++i) graph.add_edge(k + i, 2 * k + i);
        require(graph.solve() == k);
        for (int i = 0; i < k; ++i) {
            for (int j = 0; j < k; ++j) graph.add_edge(i, k + j);
            graph.add_edge(2 * k + i, 3 * k + i);
        }
        require(graph.solve() == 2 * k);
        valid(graph);
    }
    // 長さ5の増加路。多重辺があっても両端の空き枠は1つずつ。
    constexpr int k = 68;
    GeneralMatching graph(6 * k + 1);
    for (int i = 0; i < k; ++i) {
        graph.add_edge(k + i, 2 * k + i);
        graph.add_edge(3 * k + i, 4 * k + i);
    }
    for (int i = 0; i < k; ++i) {
        for (int j = 0; j < k; ++j) graph.add_edge(i, k + j);
        graph.add_edge(2 * k + i, 3 * k + i);
        graph.add_edge(4 * k + i, 5 * k + i);
        graph.add_edge(4 * k + i, 5 * k + i);
    }
    std::vector<std::int32_t> b(graph.size(), 1);
    b.back() = 2;
    auto ids = graph.solve_b(b);
    require(ids.size() == 3 * k);
    for (auto id : ids) {
        auto [u, v] = graph.edges()[id];
        require(--b[u] == 0 && --b[v] == 0);
    }
    b.assign(graph.size(), 1);
    require(graph.solve_b(b).size() == 3 * k);

    // 密なグラフに2点の葉の成分と、相手が同じ葉を加える。
    GeneralMatching dense(45);
    for (int u = 0; u < 41; ++u)
        for (int v = 0; v < u; ++v) dense.add_edge(u, v);
    dense.add_edge(0, 41); dense.add_edge(0, 42); dense.add_edge(43, 44);
    require(dense.solve() == 22);
    valid(dense);
}

static void nested_blossoms() {
    // 2本の長い交互路の先で三角形を縮約した直後に、両方の枝と根を巻き込む。
    // 入れ子の花の中から未対応のもう1点へ抜けると完全マッチングになる。
    for (int d : {4, 30, 94, 127, 500, 999}) {
        GeneralMatching graph(4 * d + 4);
        const int a = 4 * d + 1, b = a + 1, t = a + 2;
        for (int i = 1; i < a; i += 2) graph.add_edge(i, i + 1);
        graph.add_edge(a, b);
        require(graph.solve() == 2 * d + 1);
        for (int start : {0, 2 * d}) {
            graph.add_edge(0, start + 1);
            for (int i = 2; i < 2 * d; i += 2)
                graph.add_edge(start + i, start + i + 1);
        }
        graph.add_edge(2 * d, a);
        graph.add_edge(2 * d, b);
        graph.add_edge(2 * d, 4 * d);
        graph.add_edge(b, t);
        require(graph.solve() == 2 * d + 2);
        valid(graph);
    }
    // 高次数の頂点に始点が集まる。パスと無関係な成分を増やしても結果は同じ。
    for (int pairs : {0, 2048}) {
        const int k = 5;
        GeneralMatching graph(4 * k + 2 * pairs);
        for (int i = 0; i < k; ++i) graph.add_edge(k + i, 2 * k + i);
        for (int i = 0; i < pairs; ++i) graph.add_edge(4 * k + 2 * i, 4 * k + 2 * i + 1);
        require(graph.solve() == k + pairs);
        for (int i = 0; i < k; ++i) {
            for (int j = 0; j < k; ++j) graph.add_edge(i, k + j);
            graph.add_edge(2 * k + i, 3 * k + i);
        }
        for (int i = 0; i < 65; ++i) graph.add_edge(0, k);
        require(graph.solve() == 2 * k + pairs);
        valid(graph);
    }
}

static void dense_exchanges() {
    // 4 を使った増加の後、0 に残った候補 4 は利用できない。
    GeneralMatching choices(8);
    for (auto [a, b] : std::vector<std::pair<int, int>>{
             {0, 1}, {2, 3}, {0, 4}, {2, 4}, {3, 5}, {1, 6}, {0, 7}})
        choices.add_edge(a, b);
    for (int i = 0; i < 300; ++i) choices.add_edge(2 * (i % 4), 2 * (i % 4) + 1);
    require(choices.solve() == 4);
    valid(choices);
    // 辺数が多く、上界には届かない場合。
    GeneralMatching star(8);
    for (int i = 0; i < 300; ++i) star.add_edge(0, 1 + i % 7);
    require(star.solve() == 1);
    valid(star);
    // 三角形の両端から同じ点を提案しても、その点を2度は使えない。
    GeneralMatching triangle(4);
    for (int i = 0; i < 95; ++i) {
        triangle.add_edge(0, 1);
        triangle.add_edge(2, 0);
        triangle.add_edge(1, 2);
    }
    for (int i = 0; i < 3; ++i) triangle.add_edge(1, 3);
    require(triangle.solve() == 2);
    valid(triangle);
    // 密でも次数2の頂点を含めば通常探索に渡す。
    GeneralMatching two(4);
    for (int i = 0; i < 130; ++i) two.add_edge(0, 1);
    for (int i = 0; i < 2; ++i) {
        two.add_edge(2, 0);
        two.add_edge(1, 3);
    }
    require(two.solve() == 2);
    valid(two);
    GeneralMatching g(9);
    auto view = g.partners();
    for (int i = 0; i < 310; ++i) g.add_edge(0, 1);
    g.add_edge(2, 0);
    g.add_edge(1, 2);
    g.add_edge(1, 3);
    require(g.solve() == 2 && view.data() == g.partners().data());
    valid(g);
    // 以前の候補が別の組に入った後の交換。孤立点も残す。
    g.add_edge(4, 5);
    g.add_edge(6, 4);
    g.add_edge(6, 7);
    g.add_edge(5, 8);
    require(g.solve() == 4);
    valid(g);
    // 1本と3本の道だけでは上界に届かない。通常探索へ戻って長さ5の道を使う。
    GeneralMatching path(6);
    for (int i = 0; i < 202; ++i) path.add_edge(1, 2);
    for (int i = 0; i < 3; ++i) {
        path.add_edge(3, 4);
        path.add_edge(0, 1);
        path.add_edge(2, 3);
        path.add_edge(4, 5);
    }
    require(path.solve() == 3);
    valid(path);
}

int main(){
    dense_exchanges();
    competing_roots();nested_blossoms();
    bounded_matching();
    const auto maximum_edges = std::vector<std::int32_t>{}.max_size() / 2;
    require(sirkit::detail::GeneralMatchingArcCount(maximum_edges) == 2 * maximum_edges);
    bool rejected_capacity = false;
    try { (void)sirkit::detail::GeneralMatchingArcCount(maximum_edges + 1); }
    catch (const std::length_error&) { rejected_capacity = true; }
    require(rejected_capacity);
    exhaustive();random_and_blossoms();ownership();long_path();many_odd_cycles();search_tree_transitions();
    std::cout<<"GeneralMatching independent checks="<<checks<<'\n';
}
