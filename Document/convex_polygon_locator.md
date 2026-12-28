# ConvexPolygonLocator

整数座標の凸多角形について、点の内外、接線、最近点、内積・外積の極値、直線などとの共通部分を各 `O(log(n+2))` 時間で求めます。直径と最小幅は各 `O(n+1)` 時間です。`n` は頂点数です。

## 使い方

```cpp
using sirkit::geo::PointI;
std::vector<PointI> v{{0, 0}, {4, 0}, {4, 3}, {0, 3}};
const auto poly = sirkit::geo::convex_polygon_view(v);
assert(poly.locate({2, 1}) == sirkit::geo::Location::Inside);
const auto t = poly.tangents({6, 1}).value();
assert(t.counterclockwise == 1 && t.clockwise == 2);
assert(poly.nearest({6, 1})->distance == 2);
assert(poly.dot_extrema({1, 2})->maximum == 10);
assert(poly.cross_extrema({1, 2})->minimum == -8); // y - 2x が最小になるのは (4,0)
assert(poly.segment_intersection({-1, 1}, {5, 1}).through_interior);
assert(poly.diameter()->squared_distance == 25);
assert(poly.minimum_width()->width == 3);
```

[全操作の使用例](../Examples/convex_polygon_locator_example.cpp)では、頂点をコピーして持つ方法も示します。

以下の名前空間は `sirkit::geo` です。`P` は [`Point<T, C>`](geometry_point.md) の略記です。`T` は座標、`C` は計算用の符号付き整数型です。入力座標と、使う演算の座標差、積、内積・外積の各項と和差、二乗距離を `C` に収めてください。交点・最近点の座標は `RealPoint`、距離と幅は `long double` の近似値です。計算量は `C` の算術演算と変換を定数時間としたものです。多倍長整数を使うと、1回の演算にかかる時間や作業領域は桁数にも依存します。

## 凸性の判定

```text
template <std::signed_integral T, class C>
bool is_convex_polygon(const std::vector<Point<T, C>>& vertices, bool strict = true)
```

頂点が凸多角形の境界を時計回りか反時計回りに一周する順なら真です。`strict=false` では辺の途中の点も許します。3点未満、全点が一直線、頂点の重複、折り返し、自己交差は偽です。末尾に始点を重ねずに渡します。時間 `O(n+1)`、追加領域 `O(1)` です。

## 頂点を所有する場合

```text
template <std::signed_integral T = std::int64_t, class C = DefaultCalc<T>, bool Borrowed = false>
class ConvexPolygonLocator
explicit ConvexPolygonLocator(std::vector<P> vertices = {}) requires (!Borrowed)
```

`ConvexPolygonLocator poly(v);` とすると、凸多角形の頂点を辞書順最小の点から反時計回りに並べ直して保持します。どちらの周回順でも構いません。連続する重複点、末尾に重ねた始点、辺の途中の点を除きます。空列や1点も使え、一直線上の点列は両端にまとめます。凸性は検査しません。構築の時間・領域は `O(n+1)` です。

## 頂点をそのまま参照する場合

```text
template <std::signed_integral T, class C>
auto convex_polygon_view(const std::vector<Point<T, C>>& vertices)
template <std::signed_integral T, class C, std::size_t Extent>
auto convex_polygon_view(std::span<const Point<T, C>, Extent> vertices)
template <std::size_t Extent>
explicit ConvexPolygonLocator(std::span<const P, Extent> vertices) requires (Borrowed)
```

`convex_polygon_view` は `ConvexPolygonLocator<T, C, true>` を返します。3点以上なら、重複点も辺の途中の点もない凸多角形を**反時計回り**に渡します。先頭はどの頂点でも構いません。空列、1点、異なる2点にも対応します。

構築は時間・追加領域とも `O(1)` です。頂点の検査やコピーは行いません。使用中は元の列を変更・破棄しないでください。一時的な `vector` は渡せません。

## 頂点列と添字

```text
const std::vector<P>& vertices() const &       // 所有する場合
const std::span<const P>& vertices() const &   // 参照する場合
std::size_t size() const
bool empty() const
```

頂点列への参照、頂点数、空かどうかを各 `O(1)` 時間で返します。参照はこのオブジェクトを変更・破棄するまで使えます。以降の返り値の添字はすべて `vertices()` 上で0始まりです。辺 `i` は頂点 `i` から次の頂点へ向かい、末尾の次は先頭です。

## 点の内外

```text
Location locate(const P& point) const
```

内部なら `Location::Inside`、境界上なら `Location::Boundary`、外部なら `Location::Outside` です。空なら常に外部、1点や線分の場合はその上だけが境界です。時間 `O(log(n+2))`、追加領域 `O(1)` です。

## 接線と見える辺

```text
std::optional<Tangents> tangents(const P& q) const
```

外点 `q` から見た時計回りの端の頂点を `clockwise`、反時計回りの端を `counterclockwise` に返します。同じ方向に2頂点があれば手前を選びます。空の場合や `q` が内部または境界上の場合は `std::nullopt` です。時間 `O(log(n+2))`、追加領域 `O(1)` です。

3頂点以上なら、見える辺は `counterclockwise` から `clockwise` の直前までです。例の長方形では右辺の1本です。視線と重なる辺は含めません。

```cpp
for (auto i = t.counterclockwise; i != t.clockwise; i = (i + 1) % poly.size()) {
    // 辺 i が見える
}
```

## 最近点と距離

```text
std::optional<Nearest> nearest(const P& q) const
```

内部と境界を含めて `q` に最も近い点 `point` と距離 `distance` を返します。内部や境界上なら `q` 自身と距離0、空なら `std::nullopt` です。時間 `O(log(n+2))`、追加領域 `O(1)` です。

## 内積・外積の最小値と最大値

```text
std::optional<DotExtrema> dot_extrema(const P& direction) const
std::optional<CrossExtrema> cross_extrema(const P& direction) const
```

頂点を `p` とすると、`dot_extrema` は `direction.dot(p)`、`cross_extrema` は `direction.cross(p)` を調べます。例えば方向が `{1, 2}` なら、前者は `x + 2y`、後者は `y - 2x` です。外積では方向を左に置きます。

どちらも最小値 `minimum` と最大値 `maximum`、それぞれを達成する頂点の添字 `argmin` と `argmax` を返します。`CrossExtrema` は `DotExtrema` の別名です。同点のときは1つを選び、零ベクトルも指定できます。空なら `std::nullopt` です。時間 `O(log(n+2))`、追加領域 `O(1)` です。

## 直線・半直線・線分との共通部分

```text
Section line_intersection(C a, C b, C c) const
Section line_intersection(const P& p, const P& q) const
Section ray_intersection(const P& p, const P& q) const
Section segment_intersection(const P& p, const P& q) const
```

係数で指定する直線は `ax+by=c` で、向きは `(b,-a)` です。2点で指定するときは `p` から `q` へ向かいます。半直線は `p` を、線分は両端を含みます。各操作の時間は `O(log(n+2))`、追加領域は `O(1)` です。

- `count` は共通部分が空なら0、1点なら1、線分なら2です。辺に沿って重なる場合も線分です。
- `first` と `last` は指定した向きに沿った両端です。1点なら同じ点を返します。空なら参照しないでください。
- `through_interior` は共通部分に多角形の内部の点があるときだけ真です。接するだけなら偽です。両端の近似座標が丸めで一致しても、判定には `count` とこの値を使えます。

`a=b=0` や、直線・半直線で `p=q` を指定すると `std::invalid_argument` です。`SKIP_RUNTIME_CHECKS` を定義した場合は呼び出し側で避けてください。長さ0の線分は指定できます。

## 各辺から最も遠い頂点

```text
std::vector<std::size_t> edge_farthest_vertices() const
```

辺 `i` を含む直線から最も遠い頂点の添字を、返り値の `i` 番目に格納します。同点なら、辺の始点から反時計回りに進んで最初に現れる頂点を選びます。頂点が2個以下なら頂点数と同じ長さの零列です。時間 `O(n+1)`、結果を除く追加領域 `O(1)` です。

頂点が3個以上のとき、最遠頂点が2つあれば隣り合います。もう1つあるかは、結果の添字を `j` とし、`k = (j + 1) % n` とおいて調べます。辺の両端を `a, b`、頂点列を `v` として、`a.orient(b, v[j]) == a.orient(b, v[k])` なら `k` も最遠です。

## 直径

```text
std::optional<Diameter> diameter() const
```

最も離れた2頂点 `first`、`second` と二乗距離 `squared_distance` を返します。1点なら両方の添字は0、空なら `std::nullopt` です。時間 `O(n+1)`、追加領域 `O(1)` です。

## 最小幅

```text
std::optional<Width> minimum_width() const requires (std::numeric_limits<C>::is_bounded)
```

多角形を挟む2本の平行線の距離を最小にする辺 `edge` と反対側の頂点 `vertex`、距離 `width` を返します。1点や線分では3つとも0、空なら `std::nullopt` です。固定幅の `C` で使えます。時間 `O(n+1)`、追加領域 `O(1)` です。

順不同の点列からは [凸包](convex_hull.md) を作れます。点集合の入力添字で最遠点対を得るには [Furthest Pair](furthest_pair.md) も使えます。

## 関連する操作

- 直線の片側に残る多角形の頂点列は [`convex_cut`](pages/geometry_polygon.md#geoconvex_cut)、面積だけなら [`cut_area`](polygon_chord_moments.md#直線の左側に残る面積) を使います。
- 凸多角形同士の共通部分には [`convex_polygon_intersection`](half_plane_intersection.md)、複数の半平面を満たす格子点の照会には [`HalfPlaneIndex`](half_plane_intersection.md#格子点がすべての制約を満たすかを調べる) を使います。
- 2頂点を結んで面積比を指定値に近づけるには [PolygonChordMoments](polygon_chord_moments.md)、辺の途中も使って面積を二等分するには [PolygonAreaBisectors](polygon_area_bisectors.md) を使います。

[アルゴリズム解説](algorithms/convex_polygon_locator.md)
