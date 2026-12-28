# 凸包

平面上の点を全て含む最小の凸多角形を求めます。[Polygon.cpp](../Geometry/Polygon.cpp) と [全機能版](../Geometry/geometory.cpp) に収録しています。

```cpp
std::vector<sirkit::geo::PointI> points{{1, 0}, {0, 3}, {0, 0}, {4, 0}, {1, 1}};
auto hull = sirkit::geo::convex_hull(points);
// (0,0), (4,0), (0,3) の順。辺上の (1,0) と内部の (1,1) は除く。

std::sort(points.begin(), points.end());
auto same_hull = sirkit::convex_hull_sorted(std::move(points));
```

## `geo::convex_hull`

```cpp
template<class T, class C>
std::vector<geo::Point<T, C>> geo::convex_hull(
    std::vector<geo::Point<T, C>> points, geo::Epsilon eps = {});
```

点はどのような順序で渡しても構いません。頂点を $(x,y)$ の辞書順で最小の点から反時計回りに返します。先頭の点を末尾に繰り返しません。同じ点を複数回指定しても結果は変わりません。

| 入力 | 戻り値 |
| --- | --- |
| 空 | 空列 |
| 同じ点だけ | その1点 |
| 異なる点が2個以上あり、全て一直線上 | 辞書順の最小点と最大点 |
| その他 | 凸包の頂点列。辺上の途中の点は除く |

点の個数を $n$ とします。符号付き64ビット以下の整数座標は固定長の整数として扱い、$O(n+1)$ 時間で求めます。その他の座標では $O((n+1)\log(n+2))$ 時間です。点列のコピーと作業用の領域は合わせて $O(n+1)$ です。元の列が不要なら `std::move` で渡せます。

## `convex_hull_sorted`

```cpp
template<class T, class C>
std::vector<geo::Point<T, C>> convex_hull_sorted(
    std::vector<geo::Point<T, C>> points, geo::Epsilon eps = {});
```

`sirkit::convex_hull_sorted` は、$(x,y)$ の辞書順で整列済みの点列を受け取り、同じ規則で凸包を返します。重複を含めて構いません。浮動小数点の座標でも整列時には許容誤差を使わず、`Point::operator<` の順に並べてください。時間・領域は $O(n+1)$ です。

順序が崩れていると `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` を定義したときはこの検査を省きます。

## 座標の範囲と許容誤差

- どちらの関数も符号付き64ビット以下の整数座標なら、最小値と最大値が混ざっても正確に凸包を求めます。`SIRKIT_FORCE_STANDARD_ARITHMETIC` や `GEO_DISABLE_INT128` を定義した場合も同じです。許容誤差は使いません。
- 64ビットより広い整数座標を使える環境では、差・積・外積が計算型 `C` に収まるようにしてください。
- 浮動小数点では、完全一致する点をまとめてから [向きの判定](geometry_orientation.md) に `eps` を使います。誤差の範囲に入る3点は一直線上とみなします。座標と計算途中の値は有限、`eps.abs` と `eps.rel` は非負有限とします。全座標の有限性は検査しません。

凸包を求めたあとに [面積](geometry_area.md) や [点の外積](geometry_point.md) を計算するときは、各関数の計算型に収まることを別途確認してください。

## 関連するライブラリと検証

求めた凸包への内外判定や接線の照会には [ConvexPolygonLocator](convex_polygon_locator.md) を使えます。点群から最も遠い2点だけを探す場合は [最遠点対](furthest_pair.md) も使えます。

[使用例](../Examples/geometry_example.cpp) ・ [Library Checker の Static Convex Hull](https://judge.yosupo.jp/problem/static_convex_hull) ・ [単体版の提出用コード](../Verify/current/submissions/geometry_convex_hull_split.cpp) ・ [全機能版の提出用コード](../Verify/current/submissions/geometry_convex_hull_full.cpp)

[アルゴリズム解説](algorithms/convex_hull.md)
