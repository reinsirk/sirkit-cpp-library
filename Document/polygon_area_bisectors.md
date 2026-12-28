# 凸多角形の面積二等分線

`sirkit::PolygonAreaBisectors` は、凸多角形の面積を二等分する直線のうち、指定点を通るものを1本求めます。直線と多角形の共通部分を弦と呼びます。全ての二等分線について、弦の最短と最長も求められます。

```cpp
using Polygon = sirkit::PolygonAreaBisectors;
const std::vector<Polygon::Point> v{{0, 0}, {6, 0}, {6, 8}, {0, 8}};
const Polygon cuts(v);
const auto [a, b] = cuts.bisect({3, 2});
const auto [ax, ay] = cuts.position(a);
const auto [bx, by] = cuts.position(b);
// 弦の両端は (3, 0) と (3, 8)。順序は任意。
const auto [shortest, longest] = cuts.length_range(); // 6 と 10
```

## 構築と頂点数

```text
explicit PolygonAreaBisectors(std::span<const PolygonAreaBisectors::Point> vertices)
std::size_t size() const noexcept
```

`PolygonAreaBisectors::Point` は `std::pair<std::int64_t, std::int64_t>` です。`vertices` に面積が正の凸多角形の頂点を一周分、時計回りか反時計回りに並べます。辺の途中の点も使えます。同じ点を連続させず、最後に始点を重ねずに渡してください。全ての座標の絶対値は $10^9$ 以下です。

頂点数を $n$ として、構築は $O(n)$ 時間・領域です。頂点列は内部に保存します。`size()` は $O(1)$ 時間で頂点数を返します。コピーは前処理結果を共有するので $O(1)$ 時間です。移動元の頂点数は0になり、照会できません。

## 指定点を通る二等分線

```text
std::pair<PolygonAreaBisectors::BoundaryPoint, PolygonAreaBisectors::BoundaryPoint>
bisect(PolygonAreaBisectors::Point p) const
```

点 `p` を通り、面積を二等分する直線の、境界上の2点を返します。`p` は内部・境界上・外部のどこにあっても構いません。座標の絶対値は $10^9$ 以下です。解が複数あればそのうち1つを返します。時間 $O(\log n)$、追加領域 $O(1)$ です。

`PolygonAreaBisectors::BoundaryPoint` の `edge` は0始まりの辺番号 `std::size_t`、`ratio` は $[0,1]$ の `long double` です。辺 `i` の始点を頂点 `i`、終点を頂点 `(i+1)%n` として、`ratio` が0なら始点、1なら終点です。

## 辺上の位置を座標に変換

```text
std::pair<long double, long double> position(PolygonAreaBisectors::BoundaryPoint p) const
```

`p.edge` と `p.ratio` から求めた点の $x,y$ 座標を返します。時間・追加領域ともに $O(1)$ です。

## 二等分する弦の長さの範囲

```text
std::pair<long double, long double> length_range() const
```

面積を二等分する全ての弦の最小長と最大長をこの順に返します。指定点を通るという条件は付きません。時間 $O(n)$、追加領域 $O(1)$ です。

## 精度と入力検査

辺上の比、座標、長さは近似値です。細長い多角形では座標に変換したときの丸めが大きく影響するので、辺上の比を使える間はそのまま使ってください。二等分線の方向を求めるときは、指定点から遠い方の端点に向かうベクトルを使えます。

検査が有効な場合、凸多角形の条件を満たさない頂点列には `std::invalid_argument`、範囲外の座標や辺番号、無効な比には `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` で検査を省くときも同じ条件を守ってください。

[使用例](../Examples/polygon_area_bisectors_example.cpp) ／ [最短・最長の検証](../Verify/current/submissions/polygon_area_bisectors.cpp)

頂点同士を結んで指定の面積比に近づけるには [PolygonChordMoments](polygon_chord_moments.md) を使います。指定した直線の交点は [ConvexPolygonLocator](convex_polygon_locator.md) で求められます。

[アルゴリズム解説](algorithms/polygon_area_bisectors.md)
