# 凸多角形を切り取った面積・対角線と重心

整数座標の凸多角形について、2頂点を結んで切り取った部分の面積と重心や、直線の片側に残る面積を求めます。切り取る面積を全体の4分の1に近づけたい、といった条件から対角線を探すこともできます。[本体](../Geometry/Polygon_Chord_Moments.cpp)

## 使用例

```cpp
using Polygon = sirkit::PolygonChordMoments;
const std::array<Polygon::Point, 4> v{{{0, 0}, {3, 0}, {3, 1}, {0, 3}}};
const Polygon poly(v);
const auto cut = poly.closest_area_chord(1, 4).value();
assert(cut.signed_area2 == 3);
assert(poly.slice_area2(cut.from, cut.to) * 4 == poly.total().signed_area2);
const auto center = poly.slice(cut.from, cut.to).centroid.value();
assert(center.first == 2.);
```

[実行できる使用例](../Examples/polygon_chord_moments_example.cpp)もあります。

## 構築

```text
explicit PolygonChordMoments(std::span<const PolygonChordMoments::Point> points)
```

`PolygonChordMoments::Point` は `std::pair<std::int64_t, std::int64_t>` です。凸多角形の `n` 頂点を境界に沿って順番に渡します。時計回り・反時計回りのどちらでも構いません。辺の途中に点を置けます。末尾に始点を重ねないでください。凸性は検査しません。各座標の絶対値が $10^9$ を超えると `std::out_of_range` を送出します。

前処理は `O(n+1)` 時間・領域です。元の頂点列は破棄できます。コピーは前処理したデータを共有し、移動元は空になります。

## 頂点数

```text
std::size_t size() const noexcept
```

入力した頂点数を `O(1)` 時間で返します。

## 全体と切り取った部分の面積・重心

```text
PolygonChordMoments::Result total() const
PolygonChordMoments::Result slice(std::size_t from, std::size_t to) const
std::int64_t slice_area2(std::size_t from, std::size_t to) const
```

`total()` は全体を、`slice(from,to)` は頂点 `from` から入力順に `to` まで進み、弦で閉じた部分を対象にします。反時計回りの入力では `from` から `to` に向かって右側、時計回りでは左側です。各操作は `O(1)` 時間・追加領域です。

- `signed_area2` は符号付き面積の2倍を表す `std::int64_t` です。反時計回りなら正、時計回りなら負です。`slice_area2` はこの値だけを返します。
- `centroid` は重心の座標を表す `std::optional<std::pair<double, double>>` です。面積が0なら `std::nullopt` です。`slice(i,i)` も面積0です。

両端は0始まりで `size()` 未満です。範囲外なら `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義した場合は呼び出し側で添字を確認してください。

## 直線の左側に残る面積

```text
long double cut_area(Point p, Point q) const
```

異なる2点 `p` から `q` に向かって左側の面積を非負の近似値で返します。反対側が欲しいときは2点を入れ替えます。頂点列の向きにかかわらず、残る部分が空、点、線分なら面積は0です。

```cpp
using P = sirkit::PolygonChordMoments::Point;
const std::array<P, 4> square{{{0, 0}, {6, 0}, {6, 6}, {0, 6}}};
const sirkit::PolygonChordMoments poly(square);
assert(poly.cut_area({2, 0}, {2, 6}) == 12);
assert(poly.cut_area({2, 6}, {2, 0}) == 24);
```

この操作では、凸多角形の頂点はすべて異なるものとします。辺上の中間点は含められます。`p` と `q` の各座標も絶対値 $10^9$ 以下です。2点が同じなら `std::invalid_argument`、座標が範囲外なら `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義するときは、呼び出し側で条件を確認してください。

前処理後の1回の照会は $O(\log(n+2))$ 時間、追加領域は $O(1)$ です。交点を座標に丸めず、三角形の面積を足して求めるため、細い部分も計算できます。切断後の頂点列が必要なときは [`geo::convex_cut`](pages/geometry_polygon.md#geoconvex_cut) を使います。

## 面積の割合から対角線を選ぶ

```text
std::optional<PolygonChordMoments::Chord>
closest_area_chord(std::int32_t numerator, std::int32_t denominator) const
```

隣接しない2頂点を結び、切り取った部分の面積と「全体の面積 × `numerator / denominator`」の差の絶対値を最小にします。`from` と `to` は `slice` に渡せる添字、`signed_area2` はその部分の符号付き面積の2倍です。両側を候補に含め、同じ差を達成する組が複数あれば1組を返します。辺の途中にも頂点を置いた場合、弦が辺と重なる面積0の部分も候補です。

4頂点未満なら `std::nullopt` です。`0 <= numerator <= denominator` かつ `denominator > 0` が必要です。満たさない場合は `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` を定義した場合はこの条件を呼び出し側で確認してください。時間 `O(n+1)`、追加領域 `O(1)` です。

辺の途中を端点にできる場合は [PolygonAreaBisectors](polygon_area_bisectors.md) で、指定した点を通る面積二等分線や、面積を二等分する最短・最長の弦を求められます。

[重心の検証](../Verify/current/submissions/polygon_chord_moments.cpp) ／ [直線による切断の検証](../Verify/current/submissions/polygon_cut_area.cpp) ／ [面積比の検証](../Verify/current/submissions/polygon_area_chord.cpp)

[アルゴリズム解説](algorithms/polygon_chord_moments.md)
