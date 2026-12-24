# 無向グラフの最小・最大 XOR 歩道

無向グラフの2頂点を指定して、通った辺の重みの XOR として何が得られるかを調べます。
頂点も辺も何度通っても構いません。通るたびにその辺の重みを XOR します。
同じ頂点で辺を1本も通らない歩道の値は 0 です。[本体](../Graph/Undirected_Xor_Walks.cpp)

## 使用例

```cpp
const std::array edges{sirkit::XorWalkEdge{0, 1, 6}, sirkit::XorWalkEdge{1, 2, 7},
                       sirkit::XorWalkEdge{0, 2, 4}};
const sirkit::UndirectedXorWalks walks(4, edges);

auto a = walks.min_xor(0, 2);      // 1。頂点1を経由して 6 XOR 7
auto b = walks.kth_xor(0, 2, 1);   // 4。2番目に小さい値は直通の辺の重み
auto c = walks.max_xor(0, 3);      // std::nullopt。頂点3は孤立
auto d = walks.count_pairs_in(2, 3); // 2組。(0,1) の最小値は3、(1,2) は2
```

## グラフを登録する

```text
UndirectedXorWalks(int n, std::span<const XorWalkEdge> edges)
```

`n` は頂点数、`edges` は無向辺を1本ずつ並べた配列です。
`XorWalkEdge{from, to, weight}` の両端は `0` 以上 `n` 未満の `int`、重みは `std::uint64_t` です。
自己ループ、多重辺、非連結グラフ、頂点数 0 のグラフも扱えます。

辺数を $m$ とします。64ビット固定で構築は $O(n+m+1)$ 時間、入力を除く領域は $O(n+1)$ です。
元の配列は変更せず、構築後は参照しません。コピーは独立し、$O(n+1)$ 時間・領域です。
検査が有効な場合、負の `n` には `std::invalid_argument`、辺や照会で範囲外の頂点を指定すると `std::out_of_range` を送出します。

## 連結成分と値の種類

以下の操作はすべて $O(1)$ 時間です。

| 操作 | 戻り値 |
| --- | --- |
| `size()` / `empty()` | 頂点数 / 頂点数が 0 か |
| `component_count()` | 孤立点も1成分と数えた連結成分数 |
| `component_size(v)` | 頂点 `v` と同じ成分にある頂点の数。`v` も含む |
| `connected(u, v)` | `u` と `v` の間を移動できるか |
| `xor_rank(v)` | `v` から出て `v` に戻る歩道の XOR が張る空間の次元。0 以上 64 以下 |

`r = xor_rank(v)` とすると、同じ成分の2頂点間で得られる XOR はちょうど $2^r$ 種類です。
`r == 64` なら `std::uint64_t` の全値が得られます。種類数そのものはこの型に収まりません。

## 2頂点間の XOR を調べる

`u` と `v` に始点と終点を、`k` と `x` に `std::uint64_t` の値を渡します。
最小値・最大値・順位で指定した値は `std::optional<std::uint64_t>` で返します。非連結なら `std::nullopt` です。

| 操作 | 意味 | 時間 |
| --- | --- | --- |
| `min_xor(u, v)` / `max_xor(u, v)` | 最小値 / 最大値 | 各 $O(1)$ |
| `kth_xor(u, v, k)` | 異なる値を昇順に並べたときの **0始まり** の `k` 番目。範囲外は `std::nullopt` | $O(64)$ |
| `attainable(u, v, x)` | 値が `x` の歩道があれば `true`。非連結なら `false` | $O(64)$ |

## 最小値で頂点の組を数える

対象は同じ成分にある `u < v` の組です。歩道がいくつあっても、各組は最小値で1回だけ数えます。
引数と戻り値は `std::uint64_t` です。

| 操作 | 数える組 |
| --- | --- |
| `pair_count()` | 対象の全組 |
| `count_pairs_below(x)` | 最小値が `x` 未満 |
| `count_pairs_at_most(x)` | 最小値が `x` 以下 |
| `count_pairs_equal(x)` | 最小値が `x` と等しい |
| `count_pairs_in(lo, hi)` | 最小値が閉区間 `[lo, hi]` に入る。`lo > hi` なら 0 |

`pair_count()` は $O(1)$ 時間です。他の4つはそれぞれ $O(64(n+1))$ 時間、追加 $O(64)$ 領域で、照会中に動的なメモリ確保を行いません。

[実行できる例](../Examples/undirected_xor_walks_example.cpp)・[ABC451 G の Verify](../Verify/current/submissions/undirected_xor_walks.cpp)・[有向グラフの少ビット版](xor_walk_reachability.md)

同梱の [XorBasis](xor_basis.md) と [PairXorOrder](pair_xor_order.md) は単独でも使えます。

[アルゴリズム解説](algorithms/undirected_xor_walks.md)
