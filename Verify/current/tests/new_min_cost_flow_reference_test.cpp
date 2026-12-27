// SPDX-License-Identifier: CC0-1.0
namespace sirkit {}
using namespace sirkit;
#ifndef MIN_COST_FLOW_SOURCE
#define MIN_COST_FLOW_SOURCE "../../../Graph/Min_Cost_Flow.cpp"
#endif
#include MIN_COST_FLOW_SOURCE
#include MIN_COST_FLOW_SOURCE
#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <tuple>
#include <vector>
struct InputEdge{int u,v,capacity,cost;};
std::vector<std::int64_t> enumerate(int n,const std::vector<InputEdge>&edges,int source,int sink){
 int bound=0;for(auto e:edges)bound+=e.capacity;std::vector<std::int64_t>best(bound+1,std::numeric_limits<std::int64_t>::max()),balance(n);
 auto dfs=[&](auto&&self,std::size_t i,std::int64_t cost)->void{if(i==edges.size()){for(int v=0;v<n;++v)if(v!=source&&v!=sink&&balance[v])return;if(balance[source]>0||balance[sink]!=-balance[source])return;int value=int(balance[sink]);best[value]=std::min(best[value],cost);return;}auto e=edges[i];for(int sent=0;sent<=e.capacity;++sent){balance[e.u]-=sent;balance[e.v]+=sent;self(self,i+1,cost+sent*e.cost);balance[e.u]+=sent;balance[e.v]-=sent;}};dfs(dfs,0,0);while(best.size()>1&&best.back()==std::numeric_limits<std::int64_t>::max())best.pop_back();return best;
}
template<class Cap,class Cost>void extremes(){
 const Cost maximum=std::numeric_limits<Cost>::max(),minimum=std::numeric_limits<Cost>::min();
 {MinCostFlow<Cap,Cost> graph(2);graph.add_edge(0,1,1,maximum);auto[flow,cost]=graph.flow(0,1);assert(flow==1&&cost==maximum);}
 {MinCostFlow<Cap,Cost> graph(2);graph.add_edge(0,1,1,static_cast<Cost>(-maximum));auto[flow,cost]=graph.flow(0,1);assert(flow==1&&cost==-maximum);}
 {MinCostFlow<Cap,Cost> graph(3);graph.add_edge(0,1,1,static_cast<Cost>(-maximum));graph.add_edge(1,2,1,Cost{-1});auto[flow,cost]=graph.flow(0,2);assert(flow==1&&cost==minimum);}
 {MinCostFlow<Cap,Cost> graph(2);const Cost a=maximum/2;graph.add_edge(0,1,1,static_cast<Cost>(-a));graph.add_edge(0,1,3,a);auto[flow,cost]=graph.flow(0,1);assert(flow==4&&cost==2*a);}
 {MinCostFlow<Cap,Cost> graph(2);bool caught=false;try{graph.add_edge(0,1,1,minimum);}catch(const std::overflow_error&){caught=true;}assert(caught&&graph.edge_count()==0);}
}
namespace {
template<class Error, class Call>
void rejects(Call call) {
 try { call(); }
 catch (const Error&) { return; }
 assert(false);
}

void rejected_operations() {
 rejects<std::length_error>([] { MinCostFlow<> invalid(-1); });
 constexpr auto kLimit = static_cast<std::size_t>(std::numeric_limits<int>::max());
 using sirkit::detail::CheckMinCostFlowIncidentCounts;
 CheckMinCostFlowIncidentCounts(kLimit - 1, kLimit - 1, false);
 CheckMinCostFlowIncidentCounts(kLimit - 2, kLimit - 2, true);
 rejects<std::length_error>([] { CheckMinCostFlowIncidentCounts(kLimit, 0, false); });
 rejects<std::length_error>([] { CheckMinCostFlowIncidentCounts(0, kLimit, false); });
 rejects<std::length_error>([] { CheckMinCostFlowIncidentCounts(kLimit - 1, kLimit - 1, true); });
#ifndef SKIP_RUNTIME_CHECKS
 MinCostFlow<> graph(2);
 const auto id = graph.add_edge(0, 1, 1, 0);
 rejects<std::out_of_range>([&] { (void)graph.flow(-1, 1); });
 rejects<std::out_of_range>([&] { (void)graph.get_edge(id + 1); });
 rejects<std::invalid_argument>([&] { graph.change_edge(id, 1, 2); });
 assert(graph.get_edge(id).capacity == 1 && graph.get_edge(id).flow == 0);
#endif
}

void rejected_cost_arithmetic() {
 using SmallCost = MinCostFlow<int, std::int8_t>;
 for (const std::vector<InputEdge>& edges : {
         std::vector<InputEdge>{{0, 2, 1, 100}, {2, 1, 1, 100}},  // 距離の加算
         std::vector<InputEdge>{{0, 1, 1, 127}, {2, 1, 1, -1}},   // 換算費用の上限
         std::vector<InputEdge>{{0, 1, 1, 100}, {0, 2, 1, -127}}, // ポテンシャル更新の下限
         std::vector<InputEdge>{{0, 1, 2, -100}},                 // 費用総和の下限
     }) {
  SmallCost graph(3);
  for (const auto& edge : edges)
   graph.add_edge(edge.u, edge.v, edge.capacity, static_cast<std::int8_t>(edge.cost));
  rejects<std::overflow_error>([&] { (void)graph.flow(0, 1); });
  for (const auto& edge : graph.edges()) assert(edge.flow == 0);
 }
}
}
// 費用の大きい直行辺で候補を作り、途中で同距離の列から更新する。
void zero_cost_frontier()
{
    using Pair = std::pair<int, int>;
    MinCostFlow<int, int> g(6);
    const auto expensive = g.add_edge(0, 1, 1, 8);
    g.add_edge(0, 2, 1, 2);
    g.add_edge(2, 3, 1, 0);
    g.add_edge(2, 4, 1, 0);
    g.add_edge(4, 3, 1, 0);
    g.add_edge(3, 1, 1, 0);
    g.add_edge(1, 5, 2, 10);
    assert(g.flow(0, 5, 1) == Pair(1, 12));
    assert(g.get_edge(expensive).flow == 0);
    assert((g.slope(0, 5) == std::vector<Pair>{{0, 0}, {1, 18}}));
    assert(g.flow(5, 0, 2) == Pair(2, -30));
    assert(g.get_edge(expensive).flow == 0);

    // 終点を先に確定しても、調べていない同距離の枝を次回使える。
    MinCostFlow<int, int> paths(5);
    paths.add_edge(0, 2, 1, 1);
    paths.add_edge(0, 1, 2, 1);
    paths.add_edge(1, 3, 1, 0);
    paths.add_edge(1, 4, 1, 0);
    paths.add_edge(2, 4, 1, 0);
    paths.add_edge(3, 4, 1, 0);
    assert(paths.flow(0, 4, 1) == Pair(1, 1));
    assert(paths.flow(0, 4) == Pair(2, 2));

    MinCostFlow<int, std::int16_t> bounded(4);
    bounded.add_edge(0, 1, 1, 32767);
    bounded.add_edge(2, 3, 1, -32767);
    bounded.add_edge(3, 1, 1, -1);
    rejects<std::overflow_error>([&] { (void)bounded.flow(0, 1); });
    bounded.change_cost(0, -1);
    assert((bounded.flow(0, 1) == std::pair<int, std::int16_t>(1, -1)));

    // 換算後の距離は60だが、始点側の補正を外すと160になる。
    MinCostFlow<int, std::int8_t> unit(4);
    unit.add_edge(3, 0, 1, -100);
    unit.add_edge(0, 1, 1, 80);
    unit.add_edge(1, 2, 1, 80);
    rejects<std::overflow_error>([&] { (void)unit.flow(0, 2); });
    assert(unit.get_edge(1).flow == 0 && unit.get_edge(2).flow == 0);

    MinCostFlow<int, int> cycle(3);
    cycle.add_edge(0, 1, 1, -2);
    cycle.add_edge(1, 2, 1, 1);
    const auto back = cycle.add_edge(2, 0, 1, 0);
    rejects<std::domain_error>([&] { (void)cycle.flow(0, 2); });
    cycle.change_cost(back, 1);
    assert(cycle.flow(0, 2) == Pair(1, -1));
}

void negative_initialization()
{
    using Flow = MinCostFlow<int, int>;
    using Pair = std::pair<int, int>;
    // 頂点番号を逆向きにたどる長いDAG。全辺を何度も走査しない。
    constexpr int n = 50000;
    Flow path(n);
    for (int v = 1; v < n; ++v)
    {
        path.add_edge(v, v - 1, 2, -1);
    }
    assert(path.flow(n - 1, 0, 1) == Pair(1, 1 - n));
    path.reset_flow();
    assert(path.flow(n - 1, 0) == Pair(2, 2 - n * 2));

    // 入口だけが入次数0。閉路とその下流に改善を伝え、同じ候補を重複させない。
    Flow cycle(8);
    cycle.add_edge(7, 6, 1, -4);
    cycle.add_edge(6, 5, 2, -3);
    cycle.add_edge(6, 5, 1, -5);
    cycle.add_edge(5, 4, 2, -8);
    cycle.add_edge(4, 6, 1, 13);
    cycle.add_edge(4, 3, 1, 2);
    cycle.add_edge(3, 1, 1, 1);
    cycle.add_edge(3, 2, 1, 1);
    cycle.add_edge(2, 0, 1, 0);
    cycle.add_edge(1, 0, 1, 1);
    assert(cycle.flow(7, 0) == Pair(1, -14));
    assert(cycle.flow(0, 7) == Pair(1, 14));
    const auto isolated = cycle.add_edge(0, 0, 1, -1);
    assert(cycle.flow(1, 0, 0) == Pair(0, 0));
    assert(cycle.flow(1, 1) == Pair(0, 0));
    rejects<std::domain_error>([&] { (void)cycle.flow(7, 0); });
    cycle.change_cost(isolated, 0);
    assert(cycle.flow(7, 0) == Pair(1, -14));

    // 終点の暫定距離があると、最後の候補でもヒープに積む必要がないことがある。
    for (const int via : {2, 5, 9})
    {
        Flow alternatives(3);
        alternatives.add_edge(0, 2, 1, 5);
        alternatives.add_edge(0, 1, 1, via);
        alternatives.add_edge(1, 2, 1, 1);
        assert(alternatives.flow(0, 2, 1) == Pair(1, std::min(5, via + 1)));
        assert(alternatives.flow(0, 2, 1) == Pair(1, std::max(5, via + 1)));
    }
}

void equal_cost_paths()
{
    using Pair = std::pair<int, int>;
    // 同じ限界費用の途中で上限に達してから再開する。費用の異なる辺も層をまたぐ。
    MinCostFlow<int, int> parallel(15);
    for (int v = 1; v <= 12; ++v)
    {
        parallel.add_edge(0, v, 3, -v);
        parallel.add_edge(v, 14, 2, v + 3);
        parallel.add_edge(v, 14, 1, v + 4);
        parallel.add_edge(v, 13, 1, v);
    }
    assert((parallel.slope(0, 14, 17) == std::vector<Pair>{{0, 0}, {17, 51}}));
    assert((parallel.slope(0, 14) == std::vector<Pair>{{0, 0}, {7, 21}, {19, 69}}));
    assert(!parallel.min_cut(0)[14]);
    assert(parallel.flow(14, 0, 10) == Pair(10, -40));

    // 最短辺数の経路を使い尽くした後、逆辺で対応を組み替えるとさらに流せる。
    MinCostFlow<int, int> rematch(6);
    rematch.add_edge(0, 5, 1, 0);
    rematch.add_edge(0, 5, 1, 0);
    rematch.add_edge(0, 1, 1, 0);
    rematch.add_edge(0, 2, 1, 0);
    const auto replaced = rematch.add_edge(1, 3, 1, 0);
    rematch.add_edge(1, 4, 1, 0);
    rematch.add_edge(2, 3, 1, 0);
    rematch.add_edge(3, 5, 1, 0);
    rematch.add_edge(4, 5, 1, 0);
    assert(rematch.flow(0, 5) == Pair(4, 0));
    assert(rematch.get_edge(replaced).flow == 0);

    // 長い増加路を再帰なしで処理する。
    constexpr int n = 40000;
    MinCostFlow<int, int> deep(n);
    deep.add_edge(0, n - 1, 1, 0);
    deep.add_edge(0, n - 1, 1, 0);
    for (int i = 0; i + 1 < n; ++i) deep.add_edge(i, i + 1, 1, 0);
    assert(deep.flow(0, n - 1) == Pair(3, 0));

    // 1経路ごとに費用を検査し、例外を起こした分だけは流さない。
    MinCostFlow<int, std::int8_t> small(2);
    for (int i = 0; i < 7; ++i) small.add_edge(0, 1, 1, 30);
    rejects<std::overflow_error>([&] { (void)small.flow(0, 1); });
    int sent = 0;
    for (const auto &edge : small.edges()) sent += edge.flow;
    assert(sent == 4);
    assert((small.flow(0, 1) == std::pair<int, std::int8_t>{3, 90}));
}

int main(){
 equal_cost_paths();
 negative_initialization();
 zero_cost_frontier();
 rejected_operations();
 rejected_cost_arithmetic();
 std::mt19937_64 random(20261031);std::uint64_t checks=0;
 for(int n=2;n<=6;++n)for(int rep=0;rep<700;++rep){
  std::vector<InputEdge>edges;MinCostFlow<> graph(n);std::vector<int>potential(n);for(auto&v:potential)v=int(random()%13)-6;int m=random()%9;
  for(int e=0;e<m;++e){int u=random()%n,v=random()%n,c=int(random()%3),cost;if(rep&1){if(u==v)continue;if(u>v)std::swap(u,v);cost=int(random()%13)-6;}else cost=int(random()%5)+potential[v]-potential[u];assert(graph.add_edge(u,v,c,cost)==edges.size());edges.push_back({u,v,c,cost});}
  const int source=0,sink=n-1;auto expected=enumerate(n,edges,source,sink);const std::int64_t maximum=std::int64_t(expected.size())-1;
  for(std::int64_t limit:{0,1,2,5,100}){auto copy=graph;auto[flow,cost]=copy.flow(source,sink,limit);assert(flow==std::min(maximum,limit));assert(cost==expected[flow]);std::vector<std::int64_t>balance(n);std::int64_t actual_cost=0;auto result=copy.edges();assert(result.size()==edges.size());for(std::size_t i=0;i<edges.size();++i){auto e=result[i];assert(e.from==edges[i].u&&e.to==edges[i].v&&e.capacity==edges[i].capacity&&e.cost==edges[i].cost&&e.flow>=0&&e.flow<=e.capacity);balance[e.from]-=e.flow;balance[e.to]+=e.flow;actual_cost+=e.flow*e.cost;}assert(actual_cost==cost);for(int v=0;v<n;++v)assert(balance[v]==(v==source?-flow:v==sink?flow:0));++checks;}
  auto incremental=graph;std::int64_t cumulative=0,cost_sum=0;for(int step=0;step<maximum+2;++step){auto[f,c]=incremental.flow(source,sink,1);cumulative+=f;cost_sum+=c;assert(cumulative==std::min<std::int64_t>(step+1,maximum));assert(cost_sum==expected[cumulative]);++checks;}
  auto sloped=graph;auto points=sloped.slope(source,sink);assert(points.front()==std::make_pair(std::int64_t{0},std::int64_t{0}));assert(points.back()==std::make_pair(maximum,expected.back()));std::int64_t old_unit=std::numeric_limits<std::int64_t>::min();for(std::size_t i=1;i<points.size();++i){auto[f0,c0]=points[i-1];auto[f1,c1]=points[i];assert(f1>f0);assert((c1-c0)%(f1-f0)==0);auto unit=(c1-c0)/(f1-f0);assert(unit>old_unit);old_unit=unit;for(auto f=f0;f<=f1;++f)assert(expected[f]==c0+(f-f0)*unit);++checks;}
  auto partial=graph;auto[f0,c0]=partial.flow(source,sink,std::int64_t{2});auto rest=partial.slope(source,sink);assert(rest.back()==std::make_pair(maximum-f0,expected.back()-c0));
  auto cut=sloped.min_cut(source);assert(cut[source]&&!cut[sink]);sloped.reset_flow();assert(sloped.flow(source,sink)==std::make_pair(maximum,expected.back()));auto moved=std::move(sloped);assert(sloped.size()==0);sloped=moved;assert(sloped.flow(source,sink)==std::make_pair(std::int64_t{0},std::int64_t{0}));
  const auto &same_graph = sloped;
  sloped = same_graph;
  assert(sloped.edge_count() == moved.edge_count());
 }
 for(bool disconnected:{false,true}){MinCostFlow<> graph(4);graph.add_edge(0,1,1,2);if(disconnected)graph.add_edge(2,2,1,-1);else{graph.add_edge(0,2,1,-1);graph.add_edge(2,0,1,0);}bool caught=false;try{graph.flow(0,1);}catch(const std::domain_error&){caught=true;}assert(caught);for(auto e:graph.edges())assert(e.flow==0);++checks;}
 {MinCostFlow<> graph(4);graph.add_edge(0,1,1,10);graph.add_edge(2,1,1,0);graph.add_edge(2,3,1,1);assert(graph.flow(0,1,1)==std::make_pair(std::int64_t{1},std::int64_t{10}));assert(graph.flow(1,0,1)==std::make_pair(std::int64_t{1},std::int64_t{-10}));assert(graph.get_edge(0).flow==0);assert(graph.flow(2,3,1)==std::make_pair(std::int64_t{1},std::int64_t{1}));}
 {MinCostFlow<> graph(2);auto a=graph.add_edge(0,1,1,3);assert(graph.flow(0,1)==std::make_pair(std::int64_t{1},std::int64_t{3}));graph.add_edge(0,1,2,5);assert(graph.flow(0,1)==std::make_pair(std::int64_t{2},std::int64_t{10}));graph.change_cost(a,-2);graph.reset_flow();auto points=graph.slope(0,1);assert(points.back()==std::make_pair(std::int64_t{3},std::int64_t{8}));for(std::size_t i=0;i<graph.edge_count();++i){auto e=graph.get_edge(i);graph.change_edge(i,e.capacity,0);}assert(graph.flow(0,1)==std::make_pair(std::int64_t{3},std::int64_t{8}));}
 {MinCostFlow<std::uint64_t> graph(2);auto maximum=std::numeric_limits<std::uint64_t>::max();graph.add_edge(0,1,maximum,0);assert(graph.flow(0,1)==std::make_pair(maximum,std::int64_t{0}));}
 {MinCostFlow<> graph(2);graph.add_edge(0,1,1,0);auto id=graph.add_edge(0,1,2,std::numeric_limits<std::int64_t>::max());bool caught=false;try{graph.flow(0,1);}catch(const std::overflow_error&){caught=true;}assert(caught&&graph.get_edge(0).flow==1&&graph.get_edge(id).flow==0);assert(graph.flow(0,1,1)==std::make_pair(std::int64_t{1},std::numeric_limits<std::int64_t>::max()));}
 extremes<std::int64_t,std::int64_t>();extremes<std::uint64_t,std::int64_t>();extremes<std::uint8_t,std::int8_t>();extremes<std::uint32_t,std::int32_t>();
#ifndef SKIP_RUNTIME_CHECKS
 {MinCostFlow<> graph(2);bool caught=false;try{graph.add_edge(0,1,-1,0);}catch(const std::invalid_argument&){caught=true;}assert(caught);caught=false;try{graph.flow(0,2);}catch(const std::out_of_range&){caught=true;}assert(caught);}
#endif
 {int n=200000;MinCostFlow<> graph(n);graph.reserve_edges(n);for(int i=1;i<n;++i)graph.add_edge(i-1,i,1,1);assert(graph.flow(0,n-1)==std::make_pair(std::int64_t{1},std::int64_t{n-1}));++checks;}
 std::cout<<"MinCostFlow checks="<<checks<<'\n';
}
