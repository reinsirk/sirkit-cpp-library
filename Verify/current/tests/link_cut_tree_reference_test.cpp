// SPDX-License-Identifier: CC0-1.0
namespace sirkit {}
using namespace sirkit;
#ifndef LINK_CUT_SOURCE
#define LINK_CUT_SOURCE "../../../DataStructure/Link_Cut_Tree.cpp"
#endif
#include LINK_CUT_SOURCE
#include LINK_CUT_SOURCE
#include <algorithm>
#include <array>
#include <cassert>
#include <iostream>
#include <limits>
#include <queue>
#include <random>
#include <span>
#include <string>

struct Forest {
    int n;
    std::vector<std::vector<bool>> edge;
    explicit Forest(int vertices):n(vertices),edge(n,std::vector<bool>(n)){}
    std::vector<int> path(int first,int last) const {
        std::vector<int> parent(n,-1),queue{first};parent[first]=first;
        for(std::size_t i=0;i<queue.size()&&parent[last]==-1;++i)
            for(int v=0;v<n;++v)if(edge[queue[i]][v]&&parent[v]==-1){parent[v]=queue[i];queue.push_back(v);}
        if(parent[last]==-1)return{};
        std::vector<int> result;
        for(int v=last;;v=parent[v]){result.push_back(v);if(v==first)break;}
        std::reverse(result.begin(),result.end());return result;
    }
    bool link(int u,int v){if(!path(u,v).empty())return false;edge[u][v]=edge[v][u]=true;return true;}
    bool cut(int u,int v){if(!edge[u][v])return false;edge[u][v]=edge[v][u]=false;return true;}
    std::optional<int> lca(int root,int u,int v)const{
        const auto first=path(root,u),second=path(root,v);if(first.empty()||second.empty())return{};
        int result=root;
        for(std::size_t i=0;i<std::min(first.size(),second.size())&&first[i]==second[i];++i)result=first[i];
        return result;
    }
};
using I=std::int64_t;
struct AffineAction { I a,b; };
struct SumMapping { I operator()(const AffineAction& f,I value,std::size_t n)const{return f.a*value+f.b*static_cast<I>(n);} };
struct AffineComposition { AffineAction operator()(const AffineAction& f,const AffineAction& g)const{return {f.a*g.a,f.a*g.b+f.b};} };
using SumTree=LinkCutTree<I,std::plus<I>,AffineAction,SumMapping,AffineComposition>;

void sum_tests(){
    std::mt19937_64 rng(0x1c7f0123);
    for(int iteration=0;iteration<100;++iteration){
        const int n=1+static_cast<int>(rng()%33);
        std::vector<I> values(n);for(auto& value:values)value=static_cast<I>(rng()%101)-50;
        Forest reference(n);
        std::vector<int> parents(n, -1);
        for (int i = 1; i < n; ++i) {
            if (i % 5 != 0) {
                parents[i] = static_cast<int>(rng() % i);
                assert(reference.link(i, parents[i]));
            }
        }
        auto tree = SumTree::from_parents(values, parents, 0);
        for(int step=0;step<2500;++step){
            int u=static_cast<int>(rng()%n),v=static_cast<int>(rng()%n),r=static_cast<int>(rng()%n);
            const auto path=reference.path(u,v);
            switch(rng()%14){
            case 0:assert(tree.link(u,v)==reference.link(u,v));break;
            case 1:assert(tree.cut(u,v)==reference.cut(u,v));break;
            case 2:{const I x=static_cast<I>(rng()%201)-100;tree.set(u,x);values[u]=x;break;}
            case 3:{const I x=static_cast<I>(rng()%31)-15;tree.transform(u,[&](I old){return old+x;});values[u]+=x;break;}
            case 4:{I expected=0;for(int x:path)expected+=values[x];assert(tree.path_prod(u,v)==(path.empty()?std::nullopt:std::optional<I>(expected)));break;}
            case 5:{const auto size=path.size();assert(tree.path_size(u,v)==size);assert(tree.path_length(u,v)==(size==0?std::nullopt:std::optional<std::size_t>(size-1)));break;}
            case 6:{const auto k=static_cast<std::size_t>(rng()%(n+2));assert(tree.kth_on_path(u,v,k)==(k<path.size()?std::optional<int>(path[k]):std::nullopt));break;}
            case 7:tree.make_root(r);for(int x=0;x<n;++x)if(!reference.path(r,x).empty())assert(tree.find_root(x)==r);break;
            case 8:assert(tree.lca(r,u,v)==reference.lca(r,u,v));break;
            case 9:assert(tree.connected(u,v)==!path.empty());break;
            case 10:{const AffineAction f{static_cast<I>(rng()%3)-1,static_cast<I>(rng()%11)-5};assert(tree.apply(u,v,f)==!path.empty());for(int x:path)values[x]=f.a*values[x]+f.b;break;}
            case 11:{const AffineAction f{static_cast<I>(rng()%3)-1,static_cast<I>(rng()%11)-5};tree.apply(u,f);values[u]=f.a*values[u]+f.b;break;}
            case 12:{auto copy=tree;copy.set(u,values[u]+999);assert(tree.get(u)==values[u]);auto moved=std::move(copy);assert(copy.empty()&&copy.usable());copy.reset(values);assert(copy.get(u)==values[u]);for(int x=0;x<n;++x)assert(copy.path_size(u,x)==static_cast<std::size_t>(x==u));copy=std::move(moved);assert(moved.empty());auto& same=copy;copy=same;copy=std::move(same);break;}
            case 13:assert(tree.get(u)==values[u]);break;
            }
            assert(tree.usable()&&tree.size()==static_cast<std::size_t>(n));
            if(step%31==0){
                for(int x=0;x<n;++x)assert(tree.get(x)==values[x]);
                for(int check=0;check<5;++check){
                    const int a=static_cast<int>(rng()%n),b=static_cast<int>(rng()%n);const auto p=reference.path(a,b);I sum=0;for(int x:p)sum+=values[x];
                    assert(tree.path_prod(a,b)==(p.empty()?std::nullopt:std::optional<I>(sum)));
                    assert(tree.connected(a,b)==!p.empty());assert(tree.path_size(a,b)==p.size());
                    if(!p.empty()){assert(tree.kth_on_path(a,b,0)==a);assert(tree.kth_on_path(a,b,p.size()-1)==b);}
                }
            }
        }
        auto copy=tree;tree.clear();assert(tree.empty()&&tree.usable());swap(tree,copy);assert(tree.size()==static_cast<std::size_t>(n)&&copy.empty());
        tree.reset(std::span<const I>{});assert(tree.empty());
    }
}
struct Concat { std::string operator()(const std::string&a,const std::string&b)const{return a+b;} };
struct AssignMapping { std::string operator()(char x,const std::string&,std::size_t n)const{return std::string(n,x);} };
struct AssignComposition { char operator()(char newer,char)const{return newer;} };
using StringTree=LinkCutTree<std::string,Concat,char,AssignMapping,AssignComposition>;
void noncommutative_tests(){
    std::mt19937_64 rng(0xb1d1f7);
    for(int run=0;run<70;++run){
        int n=1+static_cast<int>(rng()%26);std::vector<std::string> value(n);
        for(int i=0;i<n;++i)value[i]=std::string(1,static_cast<char>('A'+i%26));
        StringTree tree(value,"");Forest reference(n);
        for(int step=0;step<1800;++step){
            int u=static_cast<int>(rng()%n),v=static_cast<int>(rng()%n);auto p=reference.path(u,v);
            switch(rng()%8){
            case 0:assert(tree.link(u,v)==reference.link(u,v));break;
            case 1:assert(tree.cut(u,v)==reference.cut(u,v));break;
            case 2:{char c=static_cast<char>('a'+rng()%26);assert(tree.apply(u,v,c)==!p.empty());for(int x:p)value[x]=std::string(1,c);break;}
            case 3:{std::string s(1,static_cast<char>('0'+rng()%10));tree.set(u,s);value[u]=s;break;}
            case 4:tree.make_root(u);break;
            case 5:{const int root=static_cast<int>(rng()%n);assert(tree.lca(root,u,v)==reference.lca(root,u,v));break;}
            case 6:{auto copy=tree;copy.apply(u,'!');assert(tree.get(u)==value[u]);break;}
            default:assert(tree.connected(u,v)==!p.empty());break;
            }
            p=reference.path(u,v);std::string expected;for(int x:p)expected+=value[x];
            assert(tree.path_prod(u,v)==(p.empty()?std::nullopt:std::optional<std::string>(expected)));
            std::reverse(expected.begin(),expected.end());assert(tree.path_prod(v,u)==(p.empty()?std::nullopt:std::optional<std::string>(expected)));
            if(step%41==0)for(int i=0;i<n;++i)assert(tree.get(i)==value[i]);
        }
    }
}
constexpr std::uint64_t mod=998244353;
struct Function { std::uint64_t a,b; friend bool operator==(const Function&,const Function&)=default; };
struct Compose { Function operator()(const Function& first,const Function& second)const noexcept{return {first.a*second.a%mod,(first.b*second.a+second.b)%mod};} };
void composite_tests(){
    std::mt19937_64 rng(0xa771c7);
    for(int run=0;run<35;++run){
        const int n=3+static_cast<int>(rng()%25);std::vector<Function> values(n);for(auto& f:values)f={rng()%mod,rng()%mod};
        LinkCutTree<Function,Compose> tree(values,Function{1,0});Forest ref(n);
        for(int step=0;step<1800;++step){
            const int u=static_cast<int>(rng()%n),v=static_cast<int>(rng()%n);
            switch(rng()%5){case 0:assert(tree.link(u,v)==ref.link(u,v));break;case 1:assert(tree.cut(u,v)==ref.cut(u,v));break;case 2:values[u]={rng()%mod,rng()%mod};tree.set(u,values[u]);break;case 3:tree.make_root(u);break;default:break;}
            const auto p=ref.path(u,v);const auto got=tree.path_prod(u,v);assert(got.has_value()==!p.empty());
            if(got)for(auto seed:{std::uint64_t{0},std::uint64_t{1},rng()%mod}){auto expected=seed;for(int x:p)expected=(expected*values[x].a+values[x].b)%mod;assert((seed*got->a+got->b)%mod==expected);}
        }
    }
}
struct BoolOr { bool operator()(bool a,bool b)const noexcept{return a||b;} };
struct NonDefault {
    I value;
    NonDefault()=delete;
    explicit NonDefault(I x):value(x){}
};
struct MoveOnlyModSum {
    std::unique_ptr<I> modulus;
    explicit MoveOnlyModSum(I p):modulus(std::make_unique<I>(p)){}
    MoveOnlyModSum(MoveOnlyModSum&&)=default;
    MoveOnlyModSum(const MoveOnlyModSum&)=delete;
    NonDefault operator()(const NonDefault&a,const NonDefault&b)const{return NonDefault((a.value+b.value)%*modulus);}
};
void configuration_ownership(){
    using ConfigTree=LinkCutTree<NonDefault,MoveOnlyModSum>;
    const std::vector<NonDefault> values{NonDefault(4),NonDefault(6)};
    ConfigTree first(values,NonDefault(0),MoveOnlyModSum(7));assert(first.link(1,0)&&first.path_prod(0,1)->value==3);
    ConfigTree second(values,NonDefault(0),MoveOnlyModSum(11));assert(second.link(0,1)&&second.path_prod(0,1)->value==10);
    swap(first,second);assert(first.path_prod(0,1)->value==10&&second.path_prod(0,1)->value==3);
    auto copy=first;auto moved=std::move(copy);assert(copy.empty());
    copy.reset(values);assert(copy.link(1,0)&&copy.path_prod(0,1)->value==10);
    second=moved;assert(second.path_prod(1,0)->value==10);
    first.clear();assert(first.empty());first.reset(std::vector<NonDefault>{NonDefault(1),NonDefault(10)});assert(first.link(0,1)&&first.path_prod(0,1)->value==0);
}
void split_path_tests() {
    // The two branches meet below the root. Applying an action must
    // leave both the root and all off-path descendants intact.
    const std::vector<int> parents{-1, 0, 1, 1, 2, 3, 3, -1};
    const std::vector<I> values{1, 2, 3, 4, 5, 6, 7, 8};
    using Tree = LinkCutTree<I, std::plus<>, AffineAction, SumMapping, AffineComposition, true>;
    auto tree = Tree::from_parents(values, parents);
    assert(tree.apply(4, 5, {2, 1}));
    assert(tree.apply(5, 4, {3, -1}));
    assert(tree.path_prod(4, 5) == 130 && tree.path_prod(5, 4) == 130);
    assert(tree.get(0) == 1 && tree.get(6) == 7 && tree.get(7) == 8);
    const int order[]{4, 2, 1, 3, 5};
    for (std::size_t i = 0; i < 5; ++i) {
        assert(tree.kth_on_path(4, 5, i) == order[i]);
        assert(tree.kth_on_path(5, 4, i) == order[4 - i]);
    }
    assert(!tree.kth_on_path(4, 5, std::numeric_limits<std::size_t>::max()));
    assert(tree.lca(0, 4, 5) == 1 && !tree.lca(7, 4, 5));
    assert(!tree.lca(4, 4, 7) && !tree.lca(4, 7, 7));
    assert(tree.cut(1, 3));
    assert(!tree.apply(4, 5, {0, 7}));
    assert(!tree.connected(5, 4) && tree.path_size(4, 5) == 0);
    assert(tree.link(2, 3) && tree.apply(3, 3, {0, 100}));
    assert(tree.path_prod(5, 4) == 38 + 100 + 20 + 32);
    assert(tree.path_prod(0, 6) == 1 + 14 + 20 + 100 + 7);

    struct Both : Concat {
        std::pair<std::string, std::string> path_aggregate(
                const std::string& l, const std::string& lr, const std::string& x,
                const std::string& r, const std::string& rr) const {
            return {l + x + r, rr + x + lr};
        }
    };
    using Letters = LinkCutTree<std::string, Both, char, AssignMapping, AssignComposition>;
    const std::vector<std::string> labels{"a", "b", "c", "d", "e", "f", "g", "h"};
    auto letters = Letters::from_parents(labels, parents);
    assert(letters.path_prod(4, 5) == "ecbdf");
    letters.make_root(5);
    assert(letters.apply(1, 3, 'x'));
    assert(letters.path_prod(5, 4) == "fxxce");
    assert(letters.path_prod(4, 5) == "ecxxf");
    assert(letters.path_prod(0, 6) == "axxg");
}
// 非可換な文字列の連結と、適用順で結果が変わる文字の置換を組み合わせる。
// 元の木には遅延作用を残し、各回の検査はコピーした木で行う。
void pending_action_tests() {
    using Rule = std::array<char, 3>;
    struct Replace {
        std::string operator()(const Rule& f, std::string text, std::size_t size) const {
            assert(text.size() == size);
            for (char& c : text) c = f[c - 'a'];
            return text;
        }
    };
    struct Compose {
        Rule operator()(const Rule& f, Rule g) const {
            for (char& c : g) c = f[c - 'a'];
            return g;
        }
    };
    using Letters = LinkCutTree<std::string, Concat, Rule, Replace, Compose>;
    const Rule rules[]{{'b', 'a', 'c'}, {'a', 'c', 'b'}, {'b', 'c', 'a'}};
    constexpr int n = 31;
    std::vector<std::string> values;
    std::vector<int> parents(n, -1);
    Forest graph(n);
    for (int i = 0; i < n; ++i) {
        values.emplace_back(1, char('a' + i % 3));
        if (i != 0) {
            parents[i] = i < 16 ? i - 1 : i - 15;
            assert(graph.link(i, parents[i]));
        }
    }
    auto tree = Letters::from_parents(values, parents);
    for (int step = 0; step < 96; ++step) {
        const int first = step % 4 == 0 ? 0 : 16 + (step * 7) % 15;
        const int last = step % 4 == 0 ? 30 : 16 + (step * 13 + 1) % 15;
        const auto path = graph.path(first, last);
        for (int round = 0; round < 2; ++round) {
            const auto rule = rules[(step + round) % 3];
            assert(tree.apply(first, last, rule));
            for (int v : path) values[v][0] = rule[values[v][0] - 'a'];
        }
        if (step % 3 == 0) tree.make_root(last);
        if (step % 5 == 0) {
            assert(tree.cut(7, 8));
            assert(!tree.apply(0, 30, rules[0]));
            assert(!tree.kth_on_path(0, 30, 1));
            assert(tree.link(8, 7));
        }

        auto check = tree;
        const int root = (step * 11) % n;
        check.make_root(root);
        assert(check.find_root(first) == root);
        assert(check.kth_on_path(first, first, 0) == first);
        assert(!check.kth_on_path(first, first, 1));
        assert(!check.kth_on_path(first, last, n));
        assert(!check.kth_on_path(first, last, path.size()));
        std::string expected;
        for (std::size_t i = 0; i < path.size(); ++i) {
            expected += values[path[i]];
            assert(check.kth_on_path(first, last, i) == path[i]);
            assert(check.kth_on_path(last, first, path.size() - 1 - i) == path[i]);
        }
        assert(check.path_prod(first, last) == expected);
        std::reverse(expected.begin(), expected.end());
        assert(check.path_prod(last, first) == expected);
        for (int v = 0; v < n; ++v) assert(check.get(v) == values[v]);
    }
}
// T と互いに暗黙変換できる型を演算が返しても、各積は T で保存する。
struct SumValue {
    int value;
    SumValue(int x) : value(x) {}
    operator int() const { return value; }
};
struct ConvertibleSum {
    SumValue operator()(int a, int b) const { return a + b; }
};
struct ConvertedValue {
    int value;
    ConvertedValue(int v) : value(v) {}
    ConvertedValue& operator=(int) = delete;
};
struct ConvertedAdd {
    int operator()(const ConvertedValue& a, const ConvertedValue& b) const { return a.value + b.value; }
};
struct ConvertedMap {
    int operator()(int d, const ConvertedValue& v, std::size_t n) const { return v.value + d * static_cast<int>(n); }
};
void boundaries(){
    std::array<I, 2> start{7, 9};
    LinkCutTree<I> direct(start, 0), view(std::span<I>{start}, 0);
    assert(direct.link(0, 1) && direct.path_prod(1, 0) == 16);
    assert(view.get(1) == 9);
    LinkCutTree<ConvertedValue, ConvertedAdd, int, ConvertedMap, std::plus<int>> mapped(
        std::array<ConvertedValue, 3>{2, 3, 5}, 0);
    assert(mapped.link(0, 1) && mapped.link(1, 2));
    mapped.apply(1, 4);
    assert(mapped.apply(0, 2, -1));
    assert(mapped.path_prod(2, 0)->value == 11 && mapped.get(1).value == 6);
    LinkCutTree<int, ConvertibleSum> sums(std::vector{1, 2, 4});
    assert(sums.link(0, 1) && sums.link(1, 2));
    assert(sums.path_prod(0, 2) == 7 && sums.path_prod(2, 1) == 6);
    const ::sirkit::detail::NoLinkCutAction idle;
    const auto propagated = ::sirkit::detail::NoLinkCutComposition{}(idle, idle);
    (void)propagated;
    ::sirkit::detail::CheckLinkCutCapacity(2, 3);
    const auto rejected_capacity = [](std::size_t size, std::size_t nodes) {
        try { ::sirkit::detail::CheckLinkCutCapacity(size, nodes); }
        catch (const std::length_error&) { return true; }
        return false;
    };
    assert(rejected_capacity(2, 2));
    assert(rejected_capacity(static_cast<std::size_t>(std::numeric_limits<int>::max()) + 1,
                             std::numeric_limits<std::size_t>::max()));
    using Tree = LinkCutTree<>;
    assert(Tree::from_parents({}, {}).empty());
    const std::vector<I> values{1, 2, 3, 4};
    auto increasing = Tree::from_parents(values, std::vector<int>{1, 2, 3, -1});
    assert(increasing.find_root(0) == 3 && increasing.path_prod(0, 3) == 10);
    try {
        static_cast<void>(Tree::from_parents(values, std::vector<int>{-1, 0, 2, 1}));
        assert(false);
    } catch (const std::invalid_argument&) {}
    auto rooted = Tree::from_parents(values, std::vector<int>{2, 0, -1, -1});
    assert(rooted.find_root(1) == 2 && rooted.find_root(3) == 3);
    assert(rooted.path_prod(1, 2) == 6 && !rooted.path_prod(1, 3));
    try { static_cast<void>(Tree::from_parents(values, {})); assert(false); } catch (const std::invalid_argument&) {}
    for (int parent : {-2, 4}) {
        try {
            static_cast<void>(Tree::from_parents(values, std::vector<int>{-1, parent, -1, -1}));
            assert(false);
        } catch (const std::out_of_range&) {}
    }
    try {
        static_cast<void>(Tree::from_parents(values, std::vector<int>{1, 2, 0, -1}));
        assert(false);
    } catch (const std::invalid_argument&) {}
    LinkCutTree<> empty;assert(empty.empty()&&empty.usable());empty.clear();
    LinkCutTree<bool,BoolOr> bits(std::vector<bool>{false,true,false},false);assert(bits.link(2,0)&&bits.link(0,1));assert(bits.path_prod(2,1)==true);bits.set(1,false);assert(bits.path_prod(1,2)==false);
    LinkCutTree<> single(std::vector<I>{42});assert(single.get(0)==42&&!single.link(0,0)&&!single.cut(0,0));assert(single.path_prod(0,0)==42&&single.path_length(0,0)==0&&single.path_size(0,0)==1);assert(single.kth_on_path(0,0,0)==0&&!single.kth_on_path(0,0,1));assert(single.lca(0,0,0)==0);
#ifndef SKIP_RUNTIME_CHECKS
    try{empty.get(0);assert(false);}catch(const std::out_of_range&){}
    try{single.connected(-1,0);assert(false);}catch(const std::out_of_range&){}
    try{single.link(0,1);assert(false);}catch(const std::out_of_range&){}
    assert(single.usable()&&single.get(0)==42);
#endif
}
int main(){pending_action_tests();split_path_tests();boundaries();configuration_ownership();sum_tests();noncommutative_tests();composite_tests();std::cout<<"link cut independent dynamic forest/sum/affine-action/noncommutative/composite OK\n";}
