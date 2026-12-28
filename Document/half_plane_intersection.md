# 半平面・凸多角形の共通部分

境界を含む半平面を重ねたときに残る部分の頂点列を求めます。凸多角形を2つ重ねる場合は、頂点を並べ直さずに線形時間で計算できます。同じ制約に対して何度も格子点を調べる場合は、`HalfPlaneIndex` で内外を判定できます。[本体](../Geometry/Half_Plane_Intersection.cpp)

## 使い方

```cpp
using Point = std::pair<std::int64_t, std::int64_t>;
const std::array<Point, 4> a{{{0, 0}, {4, 0}, {4, 3}, {0, 3}}};
const std::array<Point, 4> b{{{4, 1}, {6, 1}, {6, 4}, {4, 4}}};
const auto common = sirkit::convex_polygon_intersection(a, b);
assert(common.size() == 2); // (4,1) と (4,3) を結ぶ線分

const std::array planes{
    sirkit::HalfPlane{-1, 0, 0},
    sirkit::HalfPlane{0, -1, 0},
    sirkit::HalfPlane{1, 1, 3},
};
const auto triangle = sirkit::half_plane_intersection(planes, {-10, -10}, {10, 10});
assert(triangle.size() == 3);

const sirkit::HalfPlaneIndex index(planes);
assert(index.contains({1, 2}));           // 境界上
assert(!index.contains({2, 2}));
assert((index.y_range(1) == Point{0, 2})); // 0, 1, 2 の3通り
assert(!index.y_range(4));
```

## 頂点列を返す2つの関数

`convex_polygon_intersection` と `half_plane_intersection` はともに `std::vector<std::pair<double, double>>` を返します。正の面積があれば頂点を反時計回りに並べ、先頭の点は末尾に繰り返しません。線分なら両端の2点、点なら1点、空なら空列です。

入力の頂点と矩形の各座標は絶対値 $10^9$ 以下の整数です。内外の判定と、同じ交点をまとめる処理には整数を使います。座標は最後に `double` へ丸めるので、異なる交点でも出力座標が一致する場合があります。

## 凸多角形を2つ重ねる

```text
std::vector<std::pair<double, double>>
convex_polygon_intersection(std::span<const Point> a, std::span<const Point> b)
```

`Point` は使用例の整数の組です。面積が正の凸多角形の頂点を、それぞれ反時計回りに並べます。開始位置は任意です。辺上に中間点を置いたり、同じ頂点を連続して並べたりできます。凸性や周回方向は検査しません。片方が3点未満なら空列です。

合計 $n$ 頂点で時間・追加領域はともに $O(n+1)$ です。

## 矩形に半平面の制約を加える

```text
std::vector<std::pair<double, double>>
half_plane_intersection(std::span<const HalfPlane> planes, Point lower, Point upper)
```

`sirkit::HalfPlane{a, b, c}` は $ax+by\le c$ を表し、3つの係数は `std::int64_t` です。$|a|,|b|\le 2\cdot10^9$、$|c|\le 2\cdot10^{18}$ とします。$a=b=0$ なら $c\ge0$ のとき制約を無視し、$c<0$ のとき空列を返します。

`lower` は矩形の左下、`upper` は右上です。幅や高さが0でも使えます。左右または上下が逆なら `std::invalid_argument` を送出します。両関数とも、範囲外の座標や係数を検出したときは `std::out_of_range` を送出します。空と決まった後の要素は検査しない場合があります。

半平面が $h$ 個なら時間は $O((h+1)\log(h+2))$、追加領域は $O(h+1)$ です。

## 格子点がすべての制約を満たすかを調べる

```text
explicit HalfPlaneIndex(std::span<const HalfPlane> planes = {})
bool contains(Point point) const
std::optional<Point> y_range(std::int64_t x) const
```

係数の範囲は `half_plane_intersection` と同じです。照会できる点の範囲は $-10^9\le x,y\le10^9$ です。構築後は入力を破棄できます。

- `contains({x, y})` は点が全制約を満たすときに `true` を返します。境界上の点も含みます。
- `y_range(x)` は横座標を固定したときに許される整数の縦座標を、両端を含む組 `{最小値, 最大値}` で返します。整数解がなければ `std::nullopt` です。例えば $2y=1$ なら、実数解があっても整数解はありません。

空の制約列では範囲内の全格子点が使えます。コピーは独立です。移動後の元のオブジェクトは制約が空の状態になります。範囲外の係数や座標を検出すると `std::out_of_range` を送出します。共通部分が空と決まれば、後の係数を検査しない場合があります。

$h$ 個の制約から $O((h+1)\log(h+2))$ 時間・$O(h+1)$ 領域で構築します。どちらの照会も $O(\log(h+2))$ 時間、追加領域 $O(1)$ です。

[ABC251 G の検証](../Verify/current/submissions/convex_polygon_translations.cpp) では、同じ多角形を平行移動して重ねた領域に格子点が入るかを調べます。

[実行できる使用例](../Examples/half_plane_intersection_example.cpp)・[PAST 2021年12月 N の検証](../Verify/current/submissions/half_plane_intersection.cpp)

凸多角形と直線の共通部分は [ConvexPolygonLocator](convex_polygon_locator.md)、直線の左側に残る面積は [PolygonChordMoments](polygon_chord_moments.md) で繰り返し求められます。

[アルゴリズム解説](algorithms/half_plane_intersection.md)
