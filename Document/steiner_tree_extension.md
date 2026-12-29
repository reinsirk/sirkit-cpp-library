# 固定した端点に頂点を追加する最小シュタイナー木

非負重みの無向グラフで、固定した端点に1頂点または2頂点を追加し、すべてを結ぶ木の最小費用を求めます。端点以外の頂点も経由できます。追加する頂点の候補が多いときに便利です。

[本体](../Graph/Steiner_Tree_Extension.cpp) は費用だけを返します。選んだ辺も必要なときは、追加分を含む端点を [minimum_steiner_tree](steiner_tree.md) に渡します。

## SteinerTreeEdge

```text
struct SteinerTreeEdge
{
    int from;
    int to;
    std::int64_t weight;
};
```

`from` と `to` は辺の両端の頂点番号です。重み `weight` は0以上とし、自己辺と多重辺も扱えます。`minimum_steiner_tree` と同じ型です。

## SteinerTreeExtension

```text
SteinerTreeExtension(int n, std::span<const SteinerTreeEdge> edges,
                     std::span<const int> terminals);
```

頂点数 `n`、無向辺の列 `edges`、固定する端点の列 `terminals` を渡します。頂点番号は `[0, n)` です。同じ端点を複数回渡しても1個と数えます。入力配列は構築後に破棄できます。

辺数を $m$、重複を含む固定端点の入力数を $T$、異なる固定端点の数を $k$ とします。$F=3^k n+2^k(n+m)\log(n+m+1)$ とおくと、構築は $O(1+T+F)$ 時間、$O(1+2^k n+m)$ 領域です。

固定端点が1個以上あり、自己辺を除いて多重辺を最も軽い1本にまとめると森になる場合、構築は $O(n+m+T)$ 時間、$O(n+m)$ 領域です。

`n` が負、$k$ が `std::size_t` のビット数以上、または $2^k n$ が `std::vector<std::uint64_t>` の要素数の上限を超えると `std::length_error` を送出します。この上限は森でも同じです。

通常版では固定端点が0個や1個のときも辺を検査し、頂点番号が範囲外なら `std::out_of_range`、負の重みがあれば `std::invalid_argument` を送出します。

## size

```text
int size() const noexcept;
```

頂点数を返します。計算量は $O(1)$ です。

## cost

```text
std::optional<std::int64_t> cost(int v) const;
```

固定した端点に頂点 `v` を追加したときの最小費用を返します。固定端点がなければ答えは0です。計算量は $O(1)$ です。

費用を求めるすべての操作で、頂点番号の範囲は `[0, n)` です。通常版では範囲外の指定に対して `std::out_of_range` を送出します。結べない場合の戻り値は `std::nullopt` です。結べる場合は `std::int64_t` の最大値と等しい費用まで扱えます。要求した答えがこの上限を超えると `std::overflow_error` を送出します。

## costs

```text
std::vector<std::optional<std::int64_t>> costs() const;
```

各頂点を1個ずつ追加した結果を頂点番号順に返します。要素 `v` は `cost(v)` と同じです。1件でも費用が上限を超えると操作全体が例外になります。時間と追加領域は $O(n+1)$ です。

## pair_costs

```text
std::vector<std::optional<std::int64_t>> pair_costs(
    std::span<const std::pair<int, int>> pairs) const;
```

各組 `(u, v)` の2頂点を同時に追加したときの最小費用を、入力順に返します。一方が固定端点の場合や `u == v` の場合も指定できます。固定端点がなければ2頂点間の最短距離です。指定した組のうち1件でも費用が上限を超えると操作全体が例外になります。

組の数を $q$、追加の表を計算する始点の数を $r$ とします。各組の左右を入れ替えて同じ始点の組をまとめるため、$r$ は第1要素の種類数と第2要素の種類数の小さい方以下です。時間は $O(1+n+q+rF)$、追加領域は $O(1+2^k n+m+q)$ です。

構築時に述べた森の条件を満たし、固定端点が1個以上あれば、時間と追加領域はともに $O(1+q)$ です。

## 使用例

固定するのは頂点0と2です。頂点3と4を同時に追加すると、頂点1から3への辺を共有できます。頂点5は孤立しています。

```cpp
const std::array<sirkit::SteinerTreeEdge, 4> edges{{{0, 1, 2}, {1, 2, 3}, {1, 3, 4}, {3, 4, 1}}};
const std::array fixed{0, 2};
const sirkit::SteinerTreeExtension extension(6, edges, fixed);
assert(extension.cost(3) == 9);
assert(!extension.cost(5));
const std::array pairs{std::pair{3, 4}, std::pair{1, 2}, std::pair{4, 5}};
const auto answers = extension.pair_costs(pairs);
assert(answers[0] == 10 && answers[1] == 5 && !answers[2]);
```

[実行できる使用例](../Examples/steiner_tree_extension_example.cpp) ・ [1頂点を追加するVerify](../Verify/current/submissions/steiner_tree_extension.cpp) ・ [2頂点を追加するVerify](../Verify/current/submissions/steiner_tree_extension_pair.cpp)

[アルゴリズム解説](algorithms/steiner_tree_extension.md)
