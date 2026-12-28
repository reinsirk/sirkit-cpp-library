# 最小分数頂点被覆と最大分数マッチング

[Fractional_Vertex_Cover.cpp](../Graph/Fractional_Vertex_Cover.cpp) は無向グラフの頂点と辺に重みを割り当てます。頂点を半分ずつ選べるので、たとえば三角形を覆うのに必要な重みは合計 $3/2$ です。

```cpp
const std::vector<std::pair<int, int>> edges{{0, 1}, {1, 2}, {2, 0}};
const auto result = sirkit::minimum_fractional_vertex_cover(4, edges);
// result.twice_size == 3
// result.twice_vertex == {1, 1, 1, 0}
// result.twice_edge == {1, 1, 1}
```

## `FractionalVertexCover`

```text
struct FractionalVertexCover {
    int twice_size;
    std::vector<int> twice_vertex, twice_edge;
};
```

返す値はすべて2倍した整数です。配列の要素は0、1、2のいずれかで、元の重みはそれぞれ0、$1/2$、1です。

- `twice_vertex[v]` は頂点 $v$ の被覆の重みの2倍です。各辺の両端で和が2以上になるように、全頂点の合計を最小にします。
- `twice_edge[i]` は入力順で $i$ 番目の辺のマッチングの重みの2倍です。どの頂点でも接続する辺の和が2以下になるように、全辺の合計を最大にします。
- `twice_size` は両方の配列に共通する合計です。孤立点の重みは0です。

## `minimum_fractional_vertex_cover`

```text
FractionalVertexCover minimum_fractional_vertex_cover(
    int n, std::span<const std::pair<int, int>> edges);
```

最小分数頂点被覆と最大分数マッチングを一組返します。解が複数あるときはそのうち一組を選びます。辺がなければ `twice_size` は0で、`twice_vertex` は長さ `n` の全要素が0の配列、`twice_edge` は空です。

頂点数 `n` は非負で、辺の両端は `[0,n)` の頂点番号です。平行辺は別の辺として扱うため、2本に重み $1/2$ ずつを割り当てることもあります。自己ループでは被覆の条件に同じ頂点の重みを2回、マッチングの条件に同じ辺の重みを2回足します。

負の頂点数には `std::length_error`、不正な端点には `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると端点の検査を省きます。

$n$ 頂点 $m$ 辺で、最悪計算量は $O((n+m+1)\sqrt{n+1})$ 時間、$O(n+m+1)$ 領域です。貪欲法で最適性を確認できる場合や、次数1の頂点とその隣を順に取り除いて全ての辺がなくなる場合は $O(n+m+1)$ 時間です。

## `fractional_vertex_cover_twice_size`

```text
int fractional_vertex_cover_twice_size(
    int n, std::span<const std::pair<int, int>> edges);
```

上と同じ入力に対し、最適値の2倍だけを返します。入力の制約と例外は共通です。辺がなければ定数時間で0を返します。頂点と辺が多い場合は、次数1の頂点を取り除く処理を省き、直接二部マッチングを求めることがあります。最悪計算量は $O((n+m+1)\sqrt{n+1})$ 時間、$O(n+m+1)$ 領域です。

[使用例](../Examples/fractional_vertex_cover_example.cpp) ／ [最適値のVerify](../Verify/current/submissions/fractional_vertex_cover.cpp) ／ [復元の検証](../Verify/current/tests/fractional_vertex_cover_reference_test.cpp) ／ [同梱の二部マッチング](bipartite_matching.md)

[アルゴリズム解説](algorithms/fractional_vertex_cover.md)
