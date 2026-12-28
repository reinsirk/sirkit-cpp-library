# 連結な全域部分グラフの数え上げ

[Connected_Spanning_Subgraphs.cpp](../Graph/Connected_Spanning_Subgraphs.cpp) は、無向グラフの辺を自由に選び、全頂点がつながる選び方を数えます。頂点集合を一部に絞ったり、指定した頂点を含む連結成分ごとに集計したりできます。

三角形には辺の選び方が 8 通りあります。3 頂点すべてがつながるのは、辺を 2 本選ぶ 3 通りと、3 本とも選ぶ 1 通りです。

```cpp
const std::array edges{std::pair{0, 1}, std::pair{1, 2}, std::pair{2, 0}};
const sirkit::ConnectedSpanningSubgraphs<> triangle(3, edges);
assert(triangle.all(0b111) == 8);
assert(triangle.connected(0b111) == 4);
const auto dist = triangle.component_distribution(0);
assert(dist[0b001] == 2);
```

## ConnectedSpanningSubgraphs

```text
template <std::uint32_t Mod = 998244353>
class ConnectedSpanningSubgraphs

ConnectedSpanningSubgraphs(
    int n, std::span<const std::pair<int, int>> edges,
    std::span<const std::uint32_t> weights = {});
```

頂点数 `n` は 0 以上 17 以下です。`edges` の各要素に、`0` から `n - 1` までの頂点番号の組を渡します。自己辺を含めても構いません。同じ 2 頂点を結ぶ平行辺は 1 本ずつ区別します。

`weights` が空なら、どの辺も重みは 1 です。重みを指定するときは辺と同じ順に同じ個数を渡します。辺の選び方ごとに選んだ辺の重みを掛け合わせ、その積の総和を `Mod` で割った余りが各操作の答えです。辺を 1 本も選ばないときの積は 1 とします。`Mod` は 2 以上の `std::uint32_t` で、合成数も使えます。

たとえば 2 頂点を結ぶ平行辺の重みが 2 と 3 なら、両端がつながる選び方の重みの総和は $2+3+2\cdot 3=11$ です。さらに重み 4 の自己辺があれば、その辺を選ぶかどうかは自由なので $11(1+4)=55$ になります。

```cpp
const std::array parallel{std::pair{0, 1}, std::pair{1, 0}, std::pair{1, 1}};
const std::array<std::uint32_t, 3> weights{2, 3, 4};
const sirkit::ConnectedSpanningSubgraphs<12> weighted(2, parallel, weights);
assert(weighted.connected(0b11) == 7);
```

辺数を $m$ とすると、構築には $O(m+3^n)$ 時間と $O(2^n)$ の追加領域が必要です。構築後に入力への参照は残りません。

## all

```text
std::uint32_t all(std::uint32_t mask) const;
```

`mask` の第 `i` ビットが 1 なら頂点 `i` を含めます。`mask` は $0$ 以上 $2^n$ 未満です。両端がこの集合に入る辺だけを対象に、辺の選び方をすべて数えます。`all(0)` は 1 です。計算量は $O(1)$ です。

## connected

```text
std::uint32_t connected(std::uint32_t mask) const;
```

`all(mask)` のうち、集合内の全頂点がつながるものを数えます。`mask` は同じく $0$ 以上 $2^n$ 未満です。空集合では 0 を返し、頂点が一つなら `all(mask)` と同じ値を返します。計算量は $O(1)$ です。

## component_distribution

```text
std::vector<std::uint32_t> component_distribution(int vertex) const;
```

`vertex` は `0` 以上 `n` 未満です。グラフ全体で辺を選び、`vertex` を含む連結成分の頂点集合ごとに集計します。長さ $2^n$ の配列を値で返し、添字は `all` と同じビット表現です。`vertex` を含まない集合には 0 が入ります。計算量は $O(2^n)$ 時間・領域です。

冒頭の `dist[0b001]` は、頂点 0 だけがその成分に残る場合を数えています。頂点 1 と 2 の間の辺を選ぶかどうかで 2 通りです。

## 入力の検査と実行環境

頂点数が範囲外なら `std::length_error` を投げます。通常版では空でない `weights` の長さが辺数と違えば `std::invalid_argument` を、辺の端点・`mask`・`vertex` が範囲外なら `std::out_of_range` を投げます。`SKIP_RUNTIME_CHECKS` を定義すると頂点数だけを検査するため、ほかの条件を満たす入力を渡してください。

x86 向けの GCC・Clang でビルドすると、対応する CPU では計算の一部に AVX2 を使います。`SIRKIT_DISABLE_SIMD` を定義すれば、標準 C++ の実装だけを使えます。

[実行できる使用例](../Examples/connected_spanning_subgraphs_example.cpp) と、[ABC213 G](https://atcoder.jp/contests/abc213/tasks/abc213_g) で 2 頂点がつながる場合を数える [Verify](../Verify/current/submissions/connected_spanning_subgraphs.cpp) があります。

[アルゴリズム解説](algorithms/connected_spanning_subgraphs.md)
