# 辺を追加できる全点対最短距離

辺を追加したり重みを減らしたりしながら、任意の2頂点の最短距離を定数時間で調べられます。[本体](../Graph/Incremental_APSP.cpp)

以下の型は名前空間 `sirkit` に属します。頂点番号は $0$ 以上 $n$ 未満、辺の重みは非負の `std::uint32_t` です。範囲外の頂点を渡すと `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると頂点番号の検査を省きます。

## `IncrementalAPSP`

```text
struct IncrementalAPSPEdge { int from, to; std::uint32_t weight; };
explicit IncrementalAPSP(int n, std::span<const IncrementalAPSPEdge> edges = {}, bool undirected = false)
```

$n$ 頂点のグラフに初期辺 `edges` を入れ、全点対の最短距離を求めます。$n < 0$ なら `std::invalid_argument` を送出します。

既定は有向グラフです。`undirected = true` なら初期辺も追加辺も両方向に通れます。自己辺と多重辺も渡せます。

初期辺を $m$ 本とすると、構築時間は最悪 $O(n^3+m)$、保持領域は $O(n^2)$ です。初期辺がなければ $O(n^2)$ 時間で構築できます。

自己辺以外の出辺を持つ各頂点で、最も軽い出辺を1本選びます。同じ重みなら入力順が先の辺を優先します。無向グラフで使うのは、さらに別の木を結ぶ辺を入力順に加えた全域森です。こうして選んだ辺だけで全距離が決まれば、構築時間は $O(n^2+m)$ です。

## `add_edge`

```text
void add_edge(int from, int to, std::uint32_t weight)
```

`from` から `to` へ重み `weight` の辺を追加します。同じ端点に軽い辺を追加すれば重みを減らせます。辺の削除や重みの増加には対応していません。操作を逆順に処理できる場合は、削除を追加に置き換えられます。

最悪 $O(n^2)$ 時間です。すでに端点間の距離が `weight` 以下なら $O(1)$ 時間で処理します。無向辺では、距離が縮む可能性のある始点と終点を両方向について一度に求めます。

## `distance`

```text
std::optional<std::int64_t> distance(int from, int to) const
```

`from` から `to` への最短距離を $O(1)$ 時間で返します。同じ頂点なら $0$、到達できなければ `std::nullopt` を返します。

## `size`

```text
std::size_t size() const noexcept
```

頂点数 $n$ を $O(1)$ 時間で返します。

## 使用例

```cpp
const std::array edges{sirkit::IncrementalAPSPEdge{0, 1, 4}};
sirkit::IncrementalAPSP paths(3, edges);
paths.add_edge(1, 2, 8);
const auto first = paths.distance(0, 2);  // 12
```

### 最短路に使える辺を調べる

[ABC051 D](https://atcoder.jp/contests/abc051/tasks/abc051_d) ではどの最短路にも使えない辺の本数を求めます。自己辺がなく重みが正の無向グラフを構築し、元の各辺 $(u,v,w)$ と最終的な距離 $d(u,v)$ を比べます。

- $w>d(u,v)$ なら、辺を両端間の最短路に置き換えると短くなるため、この辺を答えに数えます。
- $w=d(u,v)$ なら、この辺だけで $u$ から $v$ への最短路になります。同じ長さの別経路があり、距離表の構築時に省いた辺も最短路に使える辺です。

[使用例](../Examples/incremental_apsp_example.cpp)・[Verify](../Verify/current/submissions/incremental_apsp.cpp)

[アルゴリズム解説](algorithms/incremental_apsp.md)
