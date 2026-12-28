# 幾何ライブラリの選び方

各 `.cpp` は標準ヘッダー以外の依存がなく、そのまま単独で貼り付けられます。
複数のファイルを併用したり同じコードを貼り付けたりしても、部品ごとのガードで再定義を防ぎます。
基本図形と演算をまとめて使うには `geometory.cpp` を選びます。その公開APIは主に `sirkit::geo` にあり、`convex_hull_sorted`・三角形の面積関数・`circle_intersection_kind` は `sirkit` 直下にあります。

| ファイル | 主な用途・関数 |
| --- | --- |
| `Point.cpp` | `Point`、内積・外積・距離・回転・偏角順、`orientation`、`to_real` |
| `Line_Segment.cpp` | `Line/Segment`、`on_segment/intersects`、射影・反射・最近点、距離、交点 |
| `Polygon.cpp` | 面積・周長・内外判定・凸包・重心、`convex_cut`、整列済み点列用の`sirkit::convex_hull_sorted` |
| `Circle.cpp` | `Circle`、`circumcircle`、円盤の内外判定、円と直線・線分・円の交点 |
| [Rectangle_Union_Area.cpp](Rectangle_Union_Area.cpp) | [Area of Union of Rectangles](../Verify/current/submissions/rectangle_union_area.cpp) |
| [Furthest_Pair.cpp](Furthest_Pair.cpp) | [順不同の点列の最遠点対](../Document/furthest_pair.md)・[Furthest Pair of Points](../Verify/current/submissions/furthest_pair.cpp) |
| [Minimum_Enclosing_Circle.cpp](Minimum_Enclosing_Circle.cpp) | [Minimum Enclosing Circle](../Verify/current/submissions/minimum_enclosing_circle.cpp) |
| [Minkowski_Sum.cpp](Minkowski_Sum.cpp) | [G - Division Point Hull](../Verify/current/submissions/minkowski_sum.cpp) |
| [Convex_Layers.cpp](Convex_Layers.cpp) | [Convex Layers](../Verify/current/submissions/convex_layers.cpp) |
| [Euclidean_MST.cpp](Euclidean_MST.cpp) | [Euclidean MST](../Verify/current/submissions/euclidean_mst.cpp) |
| [Euclidean_MST_3D.cpp](Euclidean_MST_3D.cpp) | [Euclidean MST](../Verify/current/submissions/euclidean_mst_3d.cpp) |
| [Count_Points_In_Triangle.cpp](Count_Points_In_Triangle.cpp) | [Count Points in Triangles](../Verify/current/submissions/count_points_in_triangle.cpp) |
| [All_Furthest_Neighbors.cpp](All_Furthest_Neighbors.cpp) | [All Furthest Neighbors](../Verify/current/submissions/all_furthest_neighbors.cpp) |

上の4ファイルはそれぞれPointを含みます。Polygonは必要な線分判定とLine型、Circleは必要な線分判定も含みます。
Polygonと直線同士の交点計算を使う場合は、Line_Segmentも貼り付けてください。
各型・関数群の先頭にAPI一覧と計算量を記載しています。全機能を使う例は `../Examples/geometry_example.cpp` にあります。

## 最小例

```cpp
#include "Polygon.cpp"
#include <cassert>
#include <vector>

using namespace sirkit;
int main() {
    std::vector<geo::PointI> points{{0, 0}, {4, 0}, {0, 3}, {1, 1}};
    auto hull = geo::convex_hull(points);
    assert(geo::area(hull) == 6);
    assert(geo::contains(hull, geo::PointI{1, 1}) == geo::Location::Inside);
}
```

## 型と前提

- `Point<T,C>` の座標型はT、内積・外積・差・積の計算型はCです。整数座標では途中計算もCに収めます。`geo::convex_hull` と `sirkit::convex_hull_sorted` は符号付き64ビット以下の整数座標なら、両端の差や外積がCを超える場合も使えます。
- `PointI/PointD/PointLD` はそれぞれ `int64_t/double/long double` 座標、交点・重心は `RealPoint`（long double）です。
- 整数座標のCは、利用できればGCC／Clangの128ビット拡張、その他ではint64_tです。`SIRKIT_FORCE_STANDARD_ARITHMETIC` または既存の `GEO_DISABLE_INT128` で後者を選べます。
- 座標と通常の座標演算の結果は有限とし、`Epsilon` のabs/relには有限の非負値を指定します。整数の向きや線分は厳密に判定し、実数の判定には指定の許容幅を使います。全座標を検査する走査は行いません。
- `Line` は異なる2点、`Segment` は同一点でも使えます。円の中心は有限、半径は非負有限です。円と直線・線分の交点APIには `Line<long double>/Segment<long double>` を渡します。
- `contains(poly,p)`・面積重心は単純多角形、`convex_cut(poly,line)` は順に並べた凸多角形が前提です。cutは有向直線の左側を境界ごと残します。
- `arg_cmp` は零ベクトルを先頭に偏角・距離順で並べます。浮動小数点では丸めた偏角が等しいものを距離で比較します。
- 円の交点は円周の交差です。円盤の重なり全体を返すものではありません。許容幅内の接触は近似した接点になり、浮動小数点計算の精度に依存します。

## 編集と生成

`components/` が共通部品の編集元です。配布用の各ファイルは直接編集せず、次で同期します。

```sh
python3 Scripts/generate_geometry.py
python3 Scripts/generate_geometry.py --check
```

生成器が部品の依存を展開するため、利用時にcomponentsや生成器は不要です。
現行実装・部品・生成器はCC0-1.0で提供します。旧版の出典・許諾に関する記録は監査資料に保持しています。

## 全機能版と追加ライブラリ

| ファイル | 用途 |
| --- | --- |
| [geometory.cpp](geometory.cpp) | 従来の全機能版 |
| [Nearest_Two_points.cpp](Nearest_Two_points.cpp) | 最近点対 |
| [Radius_Pairs.cpp](Radius_Pairs.cpp) | [ABC234 Ex - Enumerate Pairs](../Verify/current/submissions/radius_pairs.cpp) |
| [angle_sort.cpp](angle_sort.cpp) | 偏角順の比較・ソート |
| [Manhattan_MST.cpp](Manhattan_MST.cpp) | [マンハッタン最小全域木](../Document/manhattan_mst.md) |
| [Rectangle_Sum.cpp](Rectangle_Sum.cpp) | [長方形内の重みの和](../Document/rectangle_sum.md) |
| [Convex_Polygon_Locator.cpp](Convex_Polygon_Locator.cpp) | [凸性・内外判定、接線、最近点、内積と外積の極値、直線との交差、直径と幅](../Document/convex_polygon_locator.md)・[ABC296 G - Polygon and Points](../Verify/current/submissions/convex_polygon_locator.cpp) |
| `Orthogonal_Polygon_Coverage.cpp` | [直交多角形の被覆数](../Document/orthogonal_polygon_coverage.md)・[ABC211 F - Rectilinear Polygons](../Verify/current/submissions/orthogonal_polygon_coverage.cpp) |
| `Kd_Tree_Point_Extractor.cpp` | [説明](../Document/kd_tree_point_extractor.md)・[AWC0163 E - Traveling to the Space Station](../Verify/current/submissions/kd_tree_point_extractor.cpp) |
| `Manhattan_Nearest_Neighbors.cpp` | [説明](../Document/manhattan_nearest_neighbors.md)・[ABC283 F - Permutation Distance](../Verify/current/submissions/manhattan_nearest_neighbors.cpp) |
| `Static_Cuboid_Sum.cpp` | [説明](../Document/static_cuboid_sum.md)・[ABC309 F - Box in Box](../Verify/current/submissions/static_cuboid_sum_box_in_box.cpp) |
| `Disk_Lattice_Points.cpp` | [説明](../Document/disk_lattice_points.md)・[Circle Lattice Points](../Verify/current/submissions/disk_lattice_points_abc191_d.cpp) |
| `Lattice_Polygon.cpp` | [説明](../Document/lattice_polygon.md)・[典型90 041 - Piles in AtCoder Farm](../Verify/current/submissions/lattice_polygon_typical90.cpp) |
| [Polygon_Area_Bisectors.cpp](Polygon_Area_Bisectors.cpp) | [指定点を通る面積二等分線と二等分する弦の長さの範囲](../Document/polygon_area_bisectors.md)・[AOJ 1394](../Verify/current/submissions/polygon_area_bisectors.cpp) |
| [Polygon_Chord_Moments.cpp](Polygon_Chord_Moments.cpp) | [弦で切った面積と重心、面積比に近い対角線、直線の左側の面積](../Document/polygon_chord_moments.md)・[ABC472 F - Centroid of a Slice](../Verify/current/submissions/polygon_chord_moments.cpp) |
| [Half_Plane_Intersection.cpp](Half_Plane_Intersection.cpp) | [半平面・凸多角形の共通部分と格子点の判定](../Document/half_plane_intersection.md)・[PAST 2021-12 N - 共通部分](../Verify/current/submissions/half_plane_intersection.cpp) |
| `Circle_Polygon_Intersection.cpp` | [説明](../Document/circle_polygon_intersection.md)・[AOJ CGL_7_H - Intersection of a Circle and a Polygon](../Verify/current/submissions/circle_polygon_intersection.cpp) |
| `L1_Origin_Line_Fit.cpp` | [説明](../Document/l1_origin_line_fit.md)・[G - Tuning](../Verify/current/submissions/l1_origin_line_fit.cpp) |
| `Integer_Geometry_3D.cpp` | [説明](../Document/integer_geometry_3d.md)・[No.622 点と三角柱の内外判定](../Verify/current/submissions/triangular_prism_position.cpp)<br>[No.132 点と平面との距離](../Verify/current/submissions/point_plane_distance_sum.cpp) |
| `Maximum_Weight_Window.cpp` | [説明](../Document/maximum_weight_window.md)・[No.3214 small square](../Verify/current/submissions/maximum_weight_window.cpp)<br>[F - Apples](../Verify/current/submissions/maximum_weight_window_apples.cpp) |
| `Chord_Crossing_Queries.cpp` | [説明](../Document/chord_crossing_queries.md)・[Chord Crossing](../Verify/current/submissions/chord_crossing_queries.cpp) |
| `Lattice_Shape_Transforms.cpp` | [説明](../Document/lattice_shape_transforms.md)・[Shapes](../Verify/current/submissions/lattice_shape_transforms.cpp) |
| `Trapezoid_Count.cpp` | [説明](../Document/trapezoid_count.md)・[E - Trapezium](../Verify/current/submissions/trapezoid_count.cpp) |
| `Dice_Orientation.cpp` | [説明](../Document/dice_orientation.md)・[XI](../Verify/current/submissions/dice_orientation_yuki1572.cpp)<br>[Dice III](../Verify/current/submissions/dice_orientation_aoj_itp1_11_c.cpp) |
| `Delaunay_Triangulation.cpp` | [説明](../Document/delaunay_triangulation.md)・[整数点のDelaunay三角形分割](../Verify/current/submissions/delaunay_triangulation_reference.cpp) |
| `Circle_Tangents.cpp` | [説明](../Document/circle_tangents.md)・[yukicoder No.3344 - Common Tangent Line](../Verify/current/submissions/circle_tangents_yuki3344.cpp) |

現在版の提出コード・検査一覧は[Verify](../Verify/current/README.md)を参照してください。

凸包の方式・整数演算・整列済み入力の扱いは[凸包の説明](../Document/convex_hull.md)を参照してください。

偏角ソートの提出コードは[angle_sort版](../Verify/current/submissions/angle_sort.cpp)と[比較関数を直接渡すstd::sort版](../Verify/current/submissions/angle_sort_std.cpp)があります。両方とも同じ入出力で比較できます。

整数の最近点対と整列済み入力の扱いは[説明](../Document/nearest_two_points.md)と[使用例](../Examples/nearest_two_points_example.cpp)を参照してください。

[円の交差](../Document/geometry_circle_intersection.md)・[内外判定](../Document/geometry_point_location.md)・[方向判定](../Document/geometry_orientation.md)・[点線分距離](../Document/geometry_point_segment_distance.md)・[線分交差](../Document/geometry_segment_intersection.md)・[面積](../Document/geometry_area.md)の前提と使用例は各説明を参照してください。
