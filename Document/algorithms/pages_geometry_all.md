# 平面幾何（全機能版）

幾何の判定は、二次元ベクトルの内積・外積から組み立てます。内積による射影は最近点、外積の符号は三点の向き、外積の和は多角形の面積に使えます。円では、接点で半径と接線が垂直になることや、二円からの距離の二乗式の差を利用します。

## 計算量

点や線分、円の定数個の組では演算数もO(1)です。凸包は比較整列にO(n log(n+1))、多角形の巻き数と面積は各辺一回のO(n+1)です。

関連する仕組みは、[点とベクトル](geometry_point.md)・[交差判定](geometry_segment_intersection.md)・[面積](geometry_area.md)・[凸包](convex_hull.md)・[円の交点](geometry_circle_intersection.md)で説明します。

[ライブラリの使い方](../pages/geometry_all.md)
