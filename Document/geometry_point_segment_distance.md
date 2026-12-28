# 点と閉線分の距離

`Geometry/Line_Segment.cpp`を貼り付ける。`geo::distance(p,segment)`は閉線分上の最近点までの距離を`long double`で返す。零長線分も扱う。`geo::closest_point(p,segment)`は最近点を返す。どちらもO(1)時間で、メモリを動的に確保しない。

線分の両端から点に向かうベクトルと、線分の方向ベクトルの内積を調べる。垂線の足が線分の外にあれば近い方の端点までの距離を返す。内側なら、外積の絶対値を線分の長さで割って距離を求める。最近点の座標を経由すると丸め誤差が加わるため、距離だけが必要なら `distance` を直接呼ぶ。

整数座標の有効桁数が `long double` の精度を超える場合は、座標の差を整数で求めてから変換する。例えば、大きな座標にある長さ1の線分でも、方向は元の2点の差から求められる。整数座標の差の二乗和が `long double` の指数範囲に収まるときは、平方根で線分の長さを求める。外積を求める2つの大きな積がほぼ等しく、引き算で有効桁が失われる場合には、整数の積の差から外積の絶対値を求め直す。

浮動小数点座標では方向を先に単位化し、方向の二乗和がそのままでは表せない場合にも対応する。入力座標は有限で、差や内積などの途中結果が表せることを前提とする。直線の2点には異なる座標を指定する。返り値は近似値であり、絶対誤差の上限は保証しない。

```cpp
geo::Segment<std::int64_t> segment{{0,0}, {4,0}};
auto d = geo::distance(geo::PointI{2,3}, segment); // 3
```

Verifyは[033 - Distance](https://atcoder.jp/contests/math-and-algorithm/tasks/math_and_algorithm_ae)。問題の3点は相異なる。零長、極端な大きさ、端点・内部の分岐は多倍長による独立ローカル検査で補う。

`Verify/current/tests/geometry_distance_reference_test.cpp`では、多倍長の投影判定と内積・外積で求めた距離と比較する。整数型の端の値、反転、平行移動、浮動小数点の座標、極端なスケールを確認する。

[アルゴリズム解説](algorithms/geometry_point_segment_distance.md)
