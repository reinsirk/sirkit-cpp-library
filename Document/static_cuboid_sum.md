# 疎な3次元の直方体和

重み付きの点と複数の直方体をまとめて渡すと、各直方体に入る点の重みの和を求められます。座標の範囲が広くても、点と照会の件数に比例する領域で計算できます。[本体](../Geometry/Static_Cuboid_Sum.cpp)

- `StaticCuboidSumPoint{x, y, z, weight}` で点を表します。同じ座標の点もそれぞれ加算します。負の重みも使えます。
- `StaticCuboidSumQuery{lower, upper}` の `lower` と `upper` には、`{x, y, z}` の配列を渡します。各軸で下端を含み、上端を含まない半開区間です。
- `static_cuboid_sum(points, queries)` は照会順に総和を返します。点がない場合や、幅が $0$ の軸がある場合、その照会の答えは $0$ です。

上端に `INT64_MAX` を指定しても、その軸の座標が `INT64_MAX` の点は含みません。したがって、どれかの座標が `INT64_MAX` の点を含む直方体は指定できません。

どの軸でも下端が上端以下になるように指定してください。通常版では下端が上端を超えると `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると、この検査を省きます。

座標、重み、戻り値の各要素の型は `std::int64_t` です。総和がこの型に収まらない場合は、$2^{64}$ で割った余りが同じになる `std::int64_t` の値を返します。点数 $N$、照会数 $Q$ に対し、時間は $O(1+(N+Q)\log^2(N+Q+2))$、追加領域は $O(1+N+Q)$ です。

```cpp
const std::array points{sirkit::StaticCuboidSumPoint{1, 2, 3, 8},
                        sirkit::StaticCuboidSumPoint{2, 2, 3, 4}};
const std::array queries{sirkit::StaticCuboidSumQuery{{0, 0, 0}, {2, 3, 4}}};
assert(sirkit::static_cuboid_sum(points, queries)[0] == 8);
```

この例では $x$ の範囲が $[0,2)$ なので、$x=2$ の点は含みません。

[実行できる使用例](../Examples/static_cuboid_sum_example.cpp)・[AtCoder Verify](../Verify/current/submissions/static_cuboid_sum_box_in_box.cpp)

平面上の[点加算・長方形和](offline_point_add_rectangle_sum.md)も使う場合は、[Offline_Point_Add_Rectangle_Sum.cpp](../DataStructure/Offline_Point_Add_Rectangle_Sum.cpp) を別途読み込んでください。

[アルゴリズム解説](algorithms/static_cuboid_sum.md)
