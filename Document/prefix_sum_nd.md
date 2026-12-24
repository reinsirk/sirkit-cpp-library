# 多次元累積和

`CumulativeSum2D<T>` は長方形、`CumulativeSum3D<T>` は直方体の和を扱います。点に値を入れるなら `add → build → query`、領域に値を足すなら `imos → build → imos_get` の順で使います。

[1次元の累積和](prefix_sum.md)と一緒に使うときは [Prefix_Sum.cpp](../Algorithm/Prefix_Sum.cpp) だけで足ります。多次元の型だけなら [Prefix_Sum_ND.cpp](../Algorithm/Prefix_Sum_ND.cpp) も使えます。

```cpp
sirkit::CumulativeSum2D<std::int64_t> grid(3, 4);
grid.add(0, 1, 5);
grid.add(2, 3, 7);
grid.build();
assert(grid.query(0, 1, 3, 4) == 12); // 行 [0, 3)、列 [1, 4)
```

位置は0始まりです。領域は各軸で左端を含み、右端を含みません。計算量の `D` は次元数、`M` は各軸の長さに1を足した値の積です。

## 各軸の長さと座標を vector で渡す

次元数 `D` はコンパイル時に決めます。各軸の長さと座標には、実行時に読み込んだ `std::vector<int>` や `std::vector<std::size_t>` をそのまま使えます。2次元・3次元の別名でも同じです。

```cpp
std::vector<int> shape{2, 3, 4};
sirkit::CumulativeSumND<std::int64_t, 3> sums(shape);
std::vector<int> point{1, 0, 2};
sums.add(point, 7);
sums.build();

std::vector<int> left{1, 0, 0};
std::vector<std::size_t> right{2, 3, 4};
assert(sums.query(left, right) == 7);
assert(sums.query(left, {2, 3, 2}) == 0); // 第3軸の右端 2 は含まない
```

範囲に加算する場合は別の表を用意します。

```cpp
sirkit::CumulativeSum3D<int> cover(shape);
cover.imos(left, right, 4);
cover.build();
assert(cover.imos_get(point) == 4);
```

- `shape`、`point`、`left`、`right` はそれぞれ長さ `D` の整数型の `std::vector` または `CumulativeSumND<T, D>::Index`（`std::array<std::size_t, D>`）です。左右で異なる型を使えます。
- 各要素は `std::size_t` に収まる非負整数です。検査有効時は、vector の長さが違うと `std::invalid_argument`、値や座標が範囲外なら `std::out_of_range` を送出します。
- vector からの変換は1本につき時間・一時領域ともに `O(D)` です。渡した vector への参照は保持しません。`shape()` の戻り値は常に `const CumulativeSumND<T, D>::Index &` です。

## 構築

```text
explicit CumulativeSum2D<T>(std::size_t h, std::size_t w);
explicit CumulativeSum3D<T>(std::size_t h, std::size_t w, std::size_t d);
explicit CumulativeSumND<T, D>(const CumulativeSumND<T, D>::Index &shape);
template <std::integral I>
explicit CumulativeSumND<T, D>(const std::vector<I> &shape);
```

各軸の長さを指定します。時間・領域は `O(M+D)` です。長さ0の軸があれば、時間・領域は `O(D)` です。`T{}` が加法の単位元となり、中間結果が収まる型を選びます。

## `add`

```text
void add(std::size_t i, std::size_t j, const T &value);
```

`build` の前に、有効な座標の1点へ値を足します。時間は `O(D)` です。

## `build`

```text
void build();
```

加算をすべて済ませてから一度呼びます。時間は `O(DM)` で、長さ0の軸があれば `O(1)` です。

## `query`

```text
T query(std::size_t i1, std::size_t j1, std::size_t i2, std::size_t j2) const;
```

`add` と `build` のあとで `[i1, i2) × [j1, j2)` の和を返します。右端には軸の長さまで指定でき、空領域の和は `T{}` です。時間は `O(2^D)` です。

## `imos`

```text
void imos(std::size_t i1, std::size_t j1, std::size_t i2, std::size_t j2, const T &value = T{1});
```

`build` の前に半開領域へ値を足します。値を省略すると1を足します。時間は `O(2^D)` です。

## `imos_get`

```text
T imos_get(std::size_t i, std::size_t j) const;
```

`imos` と `build` のあとで、有効な座標の1点の値を返します。時間は `O(D)` です。

## `shape`

```text
const CumulativeSumND<T, D>::Index &shape() const noexcept;
```

各軸の長さへの参照を `O(1)` で返します。本体の破棄後には参照を使えません。

3次元の点は `(i, j, k)`、領域は `(i1, j1, k1, i2, j2, k2)` の順で指定します。`CumulativeSumND<T, D>`（`D >= 1`）では各軸の順番を構築時と同じにします。

[使用例](../Examples/prefix_sum_nd_example.cpp) · [2次元Verify](../Verify/current/submissions/prefix_sum_2d.cpp) · [3次元Verify](../Verify/current/submissions/prefix_sum_3d.cpp) · [参考にしたNyaanの二次元累積和](https://nyaannyaan.github.io/library/data-structure-2d/2d-cumulative-sum.hpp)

[アルゴリズム解説](algorithms/prefix_sum_nd.md)
