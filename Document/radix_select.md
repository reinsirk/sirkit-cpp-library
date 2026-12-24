# 整数列の順位選択

整数列を小さい順に並べたとき、指定した順位に来る値を求めます。元の並びを残したまま中央値や上位の境界値を求めたいときに使えます。

## radix_select(values, rank)

```cpp
template <class R>
auto radix_select(const R &values, std::size_t rank)
    -> std::optional<std::ranges::range_value_t<const R>>;
```

- `values` には要素を連続して格納する `std::vector`、`std::array`、組み込み配列、`std::span` などを渡します。要素は `bool` を除く64ビット以下の整数です。負数や同じ値を何個でも含められます。
- `rank` は **0始まり** です。要素数を n とすると、最小値は 0 番目、最大値は n−1 番目です。同じ値も個別に数えます。
- 戻り値には指定順位の値が入ります。空列や `rank >= n` のときは `std::nullopt` です。入力を変更せず、入力への参照も保持しません。

```cpp
const std::vector<int> a{9, -5, 2, 2, 8, 4};
// 小さい順に並べると -5, 2, 2, 4, 8, 9
auto third = sirkit::radix_select(a, 2);         // 2
auto second_max = sirkit::radix_select(a, 4);    // 8
auto missing = sirkit::radix_select(a, 6);       // nullopt
```

### 中央の値を選ぶ

空でない配列では、下側の中央値が `(n - 1) / 2` 番目、上側が `n / 2` 番目です。奇数長なら両者は一致します。偶数長で平均が必要なら、整数のまま足してあふれないようにします。

```cpp
const auto n = a.size();  // 上の例では 6
const auto hi = *sirkit::radix_select(a, n / 2);
const auto lo = n % 2 ? hi : *sirkit::radix_select(a, (n - 1) / 2);
const double median = lo / 2.0 + hi / 2.0;  // 3.0
```

64ビット整数を浮動小数点数に変換すると丸めが生じることがあります。正確な値が必要なら中央の2値を整数のまま保持してください。

### 計算量と使い分け

整数幅が固定なら、最悪時間と追加領域はともに O(n+1) です。呼び出すたびに配列を調べます。多数の順位を同じ列から求めるときは、[基数ソート](radix_sort.md)で一度整列すると、以降は添字で値を取得できます。

[実装](../Algorithm/Radix_Select.cpp)・[使用例](../Examples/radix_select_example.cpp)・[中央値のVerify](../Verify/current/submissions/radix_select.cpp)・[アルゴリズム解説](algorithms/radix_select.md)
