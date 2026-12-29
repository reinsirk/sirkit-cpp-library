#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: c61cb3dcd03e3a1a736a243fe4436ca93757aab0303128d435e2f925e6fd1650
// Verify: https://onlinejudge.u-aizu.ac.jp/problems/GRL_1_C
// Submission: https://onlinejudge.u-aizu.ac.jp/solutions/problem/GRL_1_C/review/11883150/reinsirk/C++23
// Library: Graph/Johnson_Shortest_Paths.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（Johnson 法）: https://doi.org/10.1145/321992.321993
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/johnson_shortest_paths.md
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>
namespace sirkit{
#ifndef SIRKIT_SCC_DETAIL_DEFINED
#define SIRKIT_SCC_DETAIL_DEFINED
namespace  detail{
template<class Index>
#if defined(__GNUC__) || defined(__clang__)
[[gnu::noinline]]
#endif
inline bool outdegrees_all_one(const std::vector<Index>& degree){
for(auto it=degree.begin()+1;it!=degree.end();++it)if(*it!=1)return false;
return true;
}
#if defined(__GNUC__) || defined(__clang__)
[[gnu::noinline]]
#endif
inline std::pair<int,std::vector<int>> functional_component_ids(
int n,const std::vector<std::pair<int,int>>& edges){
constexpr int on_path=std::numeric_limits<int>::min();
std::vector<int> ids(n);
for(auto [u,v]:edges)ids[u]=~v;
auto path=std::make_unique_for_overwrite<int[]>(n);
int top=0,count=0;
for(int root=0;root<n;++root){
if(ids[root]>=0)continue;
int v=root,state;
while((state=ids[v])<0&&state!=on_path){
ids[v]=on_path;path[top++]=v;v=~state;
}
if(state==on_path){
int member;
do{member=path[--top];ids[member]=count;}while(member!=v);
++count;
}
while(top!=0)ids[path[--top]]=count++;
}
for(auto& id:ids)id=count-1-id;
return{count,std::move(ids)};
}
template<class Index>
inline std::pair<int,std::vector<int>> directed_component_ids_index(
int n,const std::vector<std::pair<int,int>>& edges){
std::vector<Index> begin(static_cast<std::size_t>(n)+ 1);
for(auto [u,v] : edges){(void)v;++begin[static_cast<std::size_t>(u)+ 1];}
if(edges.size()==static_cast<std::size_t>(n)&& outdegrees_all_one(begin))
return functional_component_ids(n,edges);
for(int v=0;v < n;++v)begin[v + 1] += begin[v];
std::vector<Index> next(begin.begin()+ 1,begin.end());
auto destination=std::make_unique_for_overwrite<int[]>(edges.size());
for(auto it=edges.rbegin();it != edges.rend();++it)
destination[--next[it->first]]=it->second;
std::vector<int> entered(n,-1),ids(n),dfs,pending;
dfs.reserve(n);pending.reserve(n);
int clock=0,count=0;
for(int root=0;root < n;++root){
if(entered[root] != -1)continue;
int v=root;
Index cursor=next[v],end=begin[v + 1];
if(cursor == end){
entered[v]=n;ids[v]=count++;
continue;
}
int low=entered[v]=clock++;
pending.push_back(v);
for(;;){
if(cursor != end){
const int u=destination[cursor++];
if(entered[u] == -1){
const Index child_cursor=next[u],child_end=begin[u + 1];
if(child_cursor == child_end){
entered[u]=n;ids[u]=count++;
continue;
}
next[v]=cursor;
ids[v]=low;
dfs.push_back(v);
v=u;
low=entered[v]=clock++;
cursor=child_cursor;end=child_end;
pending.push_back(v);
}else low=std::min(low,entered[u]);
continue;
}
const int child_low=low;
if(child_low == entered[v]){
for(;;){
const int u=pending.back();pending.pop_back();
entered[u]=n;ids[u]=count;
if(u == v)break;
}
++count;
}
if(dfs.empty())break;
v=dfs.back();dfs.pop_back();
low=std::min(ids[v],child_low);
cursor=next[v];end=begin[v + 1];
}
}
for(auto& id : ids)id=count - 1 - id;
return{count,std::move(ids)};
}
template<std::uint32_t kCompactEdgeLimit=std::numeric_limits<std::uint32_t>::max()>
inline std::pair<int,std::vector<int>> directed_component_ids(
int n,const std::vector<std::pair<int,int>>& edges){
if(edges.empty()){
std::vector<int> ids(n);
for(int v=0;v < n;++v)ids[v]=n - 1 - v;
return{n,std::move(ids)};
}
if(edges.size()<= kCompactEdgeLimit)
return directed_component_ids_index<std::uint32_t>(n,edges);
return directed_component_ids_index<std::size_t>(n,edges);
}
inline int SccVertexCount(std::size_t vertices){
if(vertices > static_cast<std::size_t>(std::numeric_limits<int>::max()))
throw std::length_error("SCC: too many vertices");
return static_cast<int>(vertices);
}
}
#endif
#ifndef SIRKIT_JOHNSON_SHORTEST_PATHS_DEFINED
#define SIRKIT_JOHNSON_SHORTEST_PATHS_DEFINED
struct JohnsonEdge
{
int from;
int to;
std::int64_t weight;
};
class JohnsonShortestPaths
{
struct Arc
{
int to;
std::int64_t weight;
};
using Row=std::vector<std::optional<std::int64_t>>;
std::vector<std::size_t> begin_;
std::vector<Arc> arcs_;
std::vector<std::int64_t> potential_;
std::vector<int> component_,head_,link_;
bool negative_cycle_=false;
enum class Result
{
feasible,
pending,
cycle
};
Result relax(std::span<const JohnsonEdge> edges,int passes,std::vector<int> &hops,int limit)
{
for(int pass=0;pass < passes;++pass)
{
bool improved=false;
for(const auto &[u,v,w] : edges)
{
const auto candidate=potential_[u] + w;
if(candidate < potential_[v])
{
hops[v]=hops[u] + 1;
if(hops[v] == limit)
{
return Result::cycle;
}
potential_[v]=candidate;
improved=true;
}
}
if(!improved)
{
return Result::feasible;
}
}
return Result::pending;
}
bool build_potentials(std::span<const JohnsonEdge> edges,std::vector<int> &hops)
{
const int n=size();
std::vector<std::pair<int,int>> endpoints;
endpoints.reserve(edges.size());
for(const auto &e : edges)
{
endpoints.emplace_back(e.from,e.to);
}
auto [count,id]=detail::directed_component_ids(n,endpoints);
std::vector<int> head(count,-1),link(n);
std::vector<std::size_t> first(static_cast<std::size_t>(count)+ 1);
for(int v=n - 1;v >= 0;--v)
{
const int c=id[v];
link[v]=std::exchange(head[c],v);
first[c] += begin_[v + 1];
}
std::vector<std::int64_t> incoming(count);
for(int c=0;c < count;++c)
{
first[c + 1] += first[c];
}
auto sorted=std::make_unique_for_overwrite<JohnsonEdge[]>(edges.size());
for(const auto &e : edges)
{
sorted[--first[id[e.from]]]=e;
}
bool sweep=count > 1;
for(int c=0;c < count;++c)
{
int vertices=0;
for(int u=head[c];u != -1;u=link[u])
{
++vertices;
potential_[u]=incoming[c];
hops[u]=0;
}
constexpr int kMaxComponentSize=32;
sweep &= vertices <= kMaxComponentSize;
auto begin=sorted.get()+ first[c],end=sorted.get()+ first[c + 1];
auto boundary=std::partition(begin,end,[&](const JohnsonEdge &e)
{
return id[e.to] == c;
});
if(relax(std::span<const JohnsonEdge>(begin,boundary),vertices,hops,vertices)!= Result::feasible)
{
return false;
}
bool adjacent=c + 1 == count;
for(auto it=boundary;it != end;++it)
{
const int next=id[it->to];
adjacent |= next == c + 1;
auto &bound=incoming[next];
bound=std::min(bound,potential_[it->from] + it->weight);
}
sweep &= adjacent;
}
if(sweep)
{
component_=std::move(id);
head_=std::move(head);
link_=std::move(link);
}
return true;
}
struct Search
{
struct State
{
std::int64_t distance;
int vertex;
bool operator<(const State &other)const noexcept
{
return distance > other.distance;
}
};
std::vector<State> heap;
std::vector<std::int64_t> dist;
Row row;
std::vector<int> reached;
static constexpr auto kInf=std::numeric_limits<std::int64_t>::max();
explicit Search(int n)
: dist(n,kInf),row(n)
{
}
void run(const JohnsonShortestPaths &g,int source)
{
for(int v : reached)
{
row[v]=std::nullopt;
dist[v]=kInf;
}
reached.clear();
dist[source]=0;
if(!g.component_.empty())
{
run_components(g,source);
return;
}
heap.push_back({0,source});
drain<false>(g,source,0);
}
template <bool ByComponent>
void drain(const JohnsonShortestPaths &g,int source,int current)
{
while(!heap.empty())
{
const auto [d,u]=heap.front();
std::pop_heap(heap.begin(),heap.end());
heap.pop_back();
if(d != dist[u])
{
continue;
}
reached.push_back(u);
row[u]=d - g.potential_[source] + g.potential_[u];
for(auto i=g.begin_[u];i < g.begin_[u + 1];++i)
{
const auto [v,w]=g.arcs_[i];
if(d + w < dist[v])
{
dist[v]=d + w;
if constexpr(ByComponent)
{
const int next=g.component_[v];
if(next != current)
{
continue;
}
}
heap.push_back({d + w,v});
std::push_heap(heap.begin(),heap.end());
}
}
}
}
void run_components(const JohnsonShortestPaths &g,int source)
{
const int count=static_cast<int>(g.head_.size());
for(int c=g.component_[source];c < count;++c)
{
const int first=g.head_[c];
if(g.link_[first] == -1)
{
const auto d=dist[first];
reached.push_back(first);
row[first]=d - g.potential_[source] + g.potential_[first];
for(auto i=g.begin_[first];i < g.begin_[first + 1];++i)
{
const auto [v,w]=g.arcs_[i];
dist[v]=std::min(dist[v],d + w);
}
continue;
}
for(int u=first;u != -1;u=g.link_[u])
{
if(dist[u] != kInf)
{
heap.push_back({dist[u],u});
}
}
std::make_heap(heap.begin(),heap.end());
drain<true>(g,source,c);
}
}
};
template <typename Consumer>
friend bool for_each_johnson_distance_row(int,std::span<const JohnsonEdge>,Consumer &&);
public:
JohnsonShortestPaths(int n,std::span<const JohnsonEdge> edges)
{
#ifndef SKIP_RUNTIME_CHECKS
if(n < 0)
{
throw std::length_error("JohnsonShortestPaths: negative vertex count");
}
const auto cap=(std::numeric_limits<std::int64_t>::max()/ 4)/ std::max(1,n);
#endif
begin_.resize(static_cast<std::size_t>(n)+ 1);
potential_.resize(n);
bool negative=false;
int previous=0;
bool ordered=true;
for(const auto &[u,v,w] : edges)
{
#ifndef SKIP_RUNTIME_CHECKS
if(u < 0 || u >= n || v < 0 || v >= n)
{
throw std::out_of_range("JohnsonShortestPaths: invalid endpoint");
}
if(w < -cap || w > cap)
{
throw std::out_of_range("JohnsonShortestPaths: weight too large for the vertex count");
}
#endif
++begin_[u + 1];
ordered=ordered && previous <= u;
previous=u;
negative=negative || w < 0;
if(w < potential_[v])
{
potential_[v]=w;
}
}
if(negative)
{
std::vector<int> hops(n);
const auto result=relax(edges,3,hops,n);
if(result == Result::cycle ||(result == Result::pending && !build_potentials(edges,hops)))
{
negative_cycle_=true;
return;
}
}
for(int u=0;u < n;++u)
{
begin_[u + 1] += begin_[u];
}
if(ordered)
{
arcs_.reserve(edges.size());
for(const auto &[u,v,w] : edges)
{
arcs_.push_back({v,w + potential_[u] - potential_[v]});
}
}
else
{
arcs_.resize(edges.size());
for(const auto &[u,v,w] : edges)
{
arcs_[begin_[u]++]={v,w + potential_[u] - potential_[v]};
}
std::copy_backward(begin_.begin(),begin_.end()- 1,begin_.end());
begin_[0]=0;
}
}
JohnsonShortestPaths(const JohnsonShortestPaths &)= default;
JohnsonShortestPaths(JohnsonShortestPaths &&other)noexcept
: begin_(std::move(other.begin_)),arcs_(std::move(other.arcs_)),
potential_(std::move(other.potential_)),component_(std::move(other.component_)),head_(std::move(other.head_)),link_(std::move(other.link_)),negative_cycle_(std::exchange(other.negative_cycle_,false))
{
}
JohnsonShortestPaths &operator=(JohnsonShortestPaths other)noexcept
{
begin_.swap(other.begin_);
arcs_.swap(other.arcs_);
potential_.swap(other.potential_);
component_.swap(other.component_);
head_.swap(other.head_);
link_.swap(other.link_);
std::swap(negative_cycle_,other.negative_cycle_);
return *this;
}
int size()const noexcept
{
return static_cast<int>(potential_.size());
}
bool has_negative_cycle()const noexcept
{
return negative_cycle_;
}
std::vector<std::optional<std::int64_t>> distances(int source)const
{
#ifndef SKIP_RUNTIME_CHECKS
if(source < 0 || source >= size())
{
throw std::out_of_range("JohnsonShortestPaths: invalid source");
}
#endif
if(negative_cycle_)
{
throw std::domain_error("JohnsonShortestPaths: negative cycle");
}
Search search(size());
search.run(*this,source);
return std::move(search.row);
}
};
template <typename Consumer>
bool for_each_johnson_distance_row(int n,std::span<const JohnsonEdge> edges,Consumer &&on_row)
{
const JohnsonShortestPaths graph(n,edges);
if(graph.has_negative_cycle())
{
return false;
}
JohnsonShortestPaths::Search search(n);
for(int u=0;u < n;++u)
{
search.run(graph,u);
std::invoke(on_row,u,std::span<const std::optional<std::int64_t>>(search.row));
}
return true;
}
#endif
}
namespace sirkit{}
using namespace sirkit;
// SPDX-License-Identifier: CC0-1.0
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
class VerifyInput{
static constexpr std::size_t buffer_size=1 << 17;
std::FILE* file_;
std::array<unsigned char,buffer_size + 1> buffer_;
std::size_t position_=0,size_=0;
bool good_=true;
int peek(){
if(position_ == size_){
size_=std::fread(buffer_.data(),1,buffer_size,file_);
buffer_[size_]=0;
position_=0;
if(size_ == 0)return EOF;
}
return buffer_[position_];
}
int skip_space(){
int c;
while((c=peek())!= EOF && c <= ' ')++position_;
if(c == EOF)good_=false;
return c;
}
public:
explicit VerifyInput(std::FILE* file=stdin): file_(file){}
VerifyInput(const VerifyInput&)= delete;
VerifyInput& operator=(const VerifyInput&)= delete;
explicit operator bool()const noexcept{return good_;}
bool operator!()const noexcept{return !good_;}
template<class T>
requires(std::is_integral_v<T> && sizeof(T)<= sizeof(std::uint64_t)
&& !std::is_same_v<T,char>)
VerifyInput& operator>>(T& result){
if(!good_)return *this;
int c=skip_space();
if(c == EOF)return *this;
bool negative=false;
if(c == '-' || c == '+'){
negative=c == '-';
++position_;
c=peek();
}
if(c == EOF){
good_=false;
return *this;
}
#ifndef SKIP_RUNTIME_CHECKS
if(c < '0' || c > '9'){
good_=false;
return *this;
}
while(c == '0'){
++position_;
c=peek();
}
std::uint64_t previous=0;
unsigned last_digit=0;
std::size_t digits=0;
#endif
std::uint64_t value=0;
#ifdef SKIP_RUNTIME_CHECKS
for(;;){
const unsigned char* first=buffer_.data()+ position_;
const unsigned char* cursor=first;
while(static_cast<unsigned>(*cursor - '0')< 10){
value=value * 10 + static_cast<unsigned>(*cursor - '0');
++cursor;
}
position_ += static_cast<std::size_t>(cursor - first);
if(position_ != size_)break;
c=peek();
if(c == EOF)break;
}
#else
while(c >= '0' && c <= '9'){
previous=value;
last_digit=static_cast<unsigned>(c - '0');
if(digits <= 20)++digits;
value=value * 10 + static_cast<unsigned>(c - '0');
++position_;
c=peek();
}
#endif
#ifndef SKIP_RUNTIME_CHECKS
constexpr auto maximum=std::numeric_limits<std::uint64_t>::max();
if((c != EOF && c > ' ')|| digits > 20
||(digits == 20 &&(previous > maximum / 10
||(previous == maximum / 10 && last_digit > maximum % 10)))){
good_=false;
return *this;
}
std::uint64_t limit=static_cast<std::uint64_t>(std::numeric_limits<T>::max());
if constexpr(std::is_signed_v<T>)limit += negative;
else if(negative && value != 0)good_=false;
if(value > limit)good_=false;
if(!good_)return *this;
#endif
if constexpr(std::is_signed_v<T>){
constexpr std::uint64_t minimum_magnitude =
static_cast<std::uint64_t>(std::numeric_limits<T>::max())+ 1;
result=negative
?(value == minimum_magnitude ? std::numeric_limits<T>::min()
: static_cast<T>(-static_cast<T>(value)))
: static_cast<T>(value);
}else result=static_cast<T>(value);
return *this;
}
VerifyInput& operator>>(char& result){
if(!good_)return *this;
const int c=skip_space();
if(c != EOF){
result=static_cast<char>(c);
++position_;
}
return *this;
}
VerifyInput& operator>>(std::string& result){
if(!good_)return *this;
int c=skip_space();
if(c == EOF)return *this;
result.clear();
for(;;){
const std::size_t first=position_;
while(position_ < size_ && buffer_[position_] > ' ')++position_;
result.append(reinterpret_cast<const char*>(buffer_.data()+ first),position_ - first);
if(position_ != size_ || peek()== EOF)break;
}
return *this;
}
template<class T> requires std::is_floating_point_v<T>
VerifyInput& operator>>(T& result){
std::string token;
*this >> token;
if(!good_)return *this;
#ifndef SKIP_RUNTIME_CHECKS
char* end=nullptr;
const long double value=std::strtold(token.c_str(),&end);
if(end != token.c_str()+ token.size())good_=false;
else result=static_cast<T>(value);
#else
result=static_cast<T>(std::strtold(token.c_str(),nullptr));
#endif
return *this;
}
};
class VerifyOutput{
static constexpr std::size_t buffer_size=1 << 17;
std::FILE* file_;
std::array<char,buffer_size> buffer_;
std::size_t size_=0;
int precision_=6;
bool fixed_=false,good_=true;
void write(std::string_view text){
while(!text.empty()&& good_){
if(size_ == buffer_.size())flush();
const auto count=std::min(text.size(),buffer_.size()- size_);
std::memcpy(buffer_.data()+ size_,text.data(),count);
size_ += count;
text.remove_prefix(count);
}
}
public:
explicit VerifyOutput(std::FILE* file=stdout): file_(file){}
VerifyOutput(const VerifyOutput&)= delete;
VerifyOutput& operator=(const VerifyOutput&)= delete;
~VerifyOutput(){flush();}
explicit operator bool()const noexcept{return good_;}
bool operator!()const noexcept{return !good_;}
VerifyOutput& fixed(int digits){
if(digits < 0)throw std::invalid_argument("negative output precision");
fixed_=true;
precision_=digits;
return *this;
}
void flush()noexcept{
std::size_t written=0;
while(written < size_ && good_){
const auto count=std::fwrite(buffer_.data()+ written,1,size_ - written,file_);
if(count == 0)good_=false;
written += count;
}
size_=0;
}
template<class T>
requires(std::is_integral_v<T> && sizeof(T)<= sizeof(std::uint64_t)
&& !std::is_same_v<T,char>)
VerifyOutput& operator<<(T value){
if constexpr(std::is_same_v<T,bool>)return *this << static_cast<char>('0' + value);
else{
constexpr std::size_t capacity=std::numeric_limits<std::uint64_t>::digits10 + 3;
if(buffer_.size()- size_ < capacity)flush();
if(!good_)return *this;
const auto end=std::to_chars(buffer_.data()+ size_,buffer_.data()+ size_ + capacity,value).ptr;
size_=static_cast<std::size_t>(end - buffer_.data());
return *this;
}
}
VerifyOutput& operator<<(char value){
if(size_ == buffer_.size())flush();
if(good_)buffer_[size_++]=value;
return *this;
}
VerifyOutput& operator<<(std::string_view value){write(value);return *this;}
VerifyOutput& operator<<(const std::string& value){write(value);return *this;}
VerifyOutput& operator<<(const char* value){write(value);return *this;}
template<class T> requires std::is_floating_point_v<T>
VerifyOutput& operator<<(T value){
char local[128];
const char* format=fixed_ ? "%.*Lf" : "%.*Lg";
const int count=std::snprintf(local,sizeof(local),format,precision_,
static_cast<long double>(value));
if(count < 0)good_=false;
else if(static_cast<std::size_t>(count)< sizeof(local))
write(std::string_view(local,static_cast<std::size_t>(count)));
else{
std::vector<char> text(static_cast<std::size_t>(count)+ 1);
std::snprintf(text.data(),text.size(),format,precision_,static_cast<long double>(value));
write(std::string_view(text.data(),static_cast<std::size_t>(count)));
}
return *this;
}
};
inline VerifyInput verify_in;
inline VerifyOutput verify_out;
#endif
#include <cstddef>
#include <vector>
int main()
{
int n{},m{};
verify_in >> n >> m;
std::vector<sirkit::JohnsonEdge> edges(m);
for(auto &[u,v,weight] : edges)
{
verify_in >> u >> v >> weight;
}
auto print_row=[](int,auto row)
{
for(std::size_t v=0;v < row.size();++v)
{
if(row[v])
{
verify_out << *row[v];
}
else
{
verify_out << "INF";
}
verify_out <<(v + 1 == row.size()? '\n' : ' ');
}
};
if(!sirkit::for_each_johnson_distance_row(n,edges,print_row))
{
verify_out << "NEGATIVE CYCLE\n";
}
}
