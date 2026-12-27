# 格子のリスト3彩色の数え上げ

[Grid_List_Colorings.cpp](../Algorithm/Grid_List_Colorings.cpp) は、長方形の格子で各マスに使える色を指定し、上下左右で隣り合うマスの色が異なる塗り方を数えます。斜めのマスは同じ色でも構いません。

## 塗り方の総数を求める

```text
std::int64_t sirkit::count_grid_list_colorings(
    std::span<const std::vector<int>> allowed, std::int64_t mod);
```

`allowed[i][j]` の下から $c$ 番目のビットが1なら、行 $i$、列 $j$ のマスに色 $c$ を使えます。行、列、ビットの番号は0始まりです。色0、1、2の指定にはそれぞれ `1`、`2`、`4` を使い、複数の色を許すときはビットごとの論理和を取ります。

```cpp
const std::vector<std::vector<int>> allowed{{1, 6, 3}, {6, 7, 4}};
const auto ways = sirkit::count_grid_list_colorings(allowed, 1000000007); // 8
const auto remainder = sirkit::count_grid_list_colorings(allowed, 5);    // 3
```

左上は色0に固定し、その右には `6`（`2 | 4`）で色1と色2を許しています。下段の中央は `7` なので全色を使えます。

戻り値は条件を満たす塗り方の総数を `mod` で割った余りです。どこかに `0` を指定すると、そのマスに使える色がないため0を返します。行数または列数が0のときは、空の塗り方1通りを数えます。`mod` が1なら、空の格子も含めて戻り値は常に0です。

### 制約と例外

- `allowed` の各行は同じ長さで、要素は0以上7以下です。違反すると `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると、この2つの検査を省略します。
- `mod` は正の `std::int64_t` です。合成数も使えます。0以下なら `std::invalid_argument` を送出します。
- $H$ 行 $W$ 列の短辺 $w=\min(H,W)$ は20以下とします。上限を超えると `std::length_error` を送出します。

`mod` と短辺の検査は常に行います。入力の格子は変更しません。

### 計算量

時間は $O(1+H+HW\,2^w)$、追加領域は $O(2^w)$ です。行と列のどちらが長くても、短い方の長さに対して指数的に増えます。

[使用例](../Examples/grid_list_colorings_example.cpp) ／ [Verify](../Verify/current/submissions/grid_list_colorings.cpp) ／ [AtCoder ABC379 G](https://atcoder.jp/contests/abc379/tasks/abc379_g)

[アルゴリズム解説](algorithms/grid_list_colorings.md)
