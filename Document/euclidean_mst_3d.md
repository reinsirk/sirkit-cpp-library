# 3次元のユークリッド最小全域木

3次元の整数点を、辺の長さの総和が最小になるようにつなぎます。辺を選ぶときは距離の二乗を整数で比較するので、丸め誤差が生じません。

```cpp
using Point = sirkit::EuclideanMstPoint3D;
const std::array points{Point{0, 0, 0}, Point{1, 2, 2}, Point{1, 2, 6}, Point{1, 2, 2}};
const auto tree = sirkit::euclidean_mst_3d(points);
long double length = 0;
for (const auto &edge : tree)
{
    length += std::sqrt(static_cast<long double>(edge.distance_squared));
}
assert(length == 7);
```

点1と点3が重なっているので、長さ0の辺で結びます。残る辺は点0と点1を結ぶ長さ3の辺と、点1と点2を結ぶ長さ4の辺です。

## 点と辺

```text
struct EuclideanMstPoint3D {
    std::int64_t x, y, z;
};
struct EuclideanMst3DEdge {
    std::size_t from, to;
    std::uint64_t distance_squared;
};
```

- `x`、`y`、`z` は各軸の座標です。それぞれの絶対値を $10^9$ 以下にしてください。
- `from` と `to` は入力の0始まりの添字で、`from < to` です。
- `distance_squared` は辺の長さの二乗です。総延長を求めるには例のように各辺の `distance_squared` の平方根を取ってから足します。平方根の計算と合計には丸め誤差が生じることがあります。

## `euclidean_mst_3d`

```text
template <class Points>
std::vector<EuclideanMst3DEdge> euclidean_mst_3d(const Points &points);
```

全点対をユークリッド距離で結んだグラフの最小全域木を返します。距離が等しい辺は `(from, to)` の辞書順で小さいものを優先します。戻り値は `(distance_squared, from, to)` の昇順です。点が0個か1個なら空の配列を返します。

`points` は `std::size(points)` で点数を取得でき、`points[i]` で各点を参照できる配列です。入力は変更しません。各点には `EuclideanMstPoint3D` のほか、64ビット以下の整数型のメンバー `x`、`y`、`z` を持つ型を使えます。[3次元整数幾何](integer_geometry_3d.md)の `Point3i` も使えます。

座標が範囲外なら `std::out_of_range` を投げます。`SKIP_RUNTIME_CHECKS` を定義した場合も座標の制約を守ってください。

点数を $n$ とし、各点の参照に $O(1)$ 時間かかるとします。最悪時間は $O(1+n^2\log(n+1))$、追加領域は $O(n+1)$ です。探索する点を KD 木で絞りますが、入力によっては多くの点を調べます。平面上の点で各軸の幅が25,000以下なら、[平面版](euclidean_mst.md)では $O(1+n\log(n+1))$ 時間で求められます。

[使用例](../Examples/euclidean_mst_3d_example.cpp) ／ [Verify（全点が $z=0$ の場合）](../Verify/current/submissions/euclidean_mst_3d.cpp)

[アルゴリズム解説](algorithms/euclidean_mst_3d.md)
