# 原点を通る直線への近似

`l1_origin_line_fit(points)` は、整数点を原点を通る同一直線へ移すときのマンハッタン距離の総和を最小化します。点を移動した先の座標は整数に限りません。

## 引数と戻り値

`points` に $n$ 個の点を `std::pair<std::int32_t, std::int32_t>` の列で渡します。`std::vector` と `std::array` はそのまま渡せます。同じ点が複数あれば、距離の和に加えるのはその個数分です。入力の順序は変わりません。

戻り値 `L1OriginLineFit` の `cost` は最小距離の和です。直線の式は `swapped` によって次のように読みます。

| `swapped` | 直線 |
| --- | --- |
| `false` | `y = slope * x` |
| `true` | `x = slope * y` |

`cost` と `slope` は既約分数の `Fraction` で、傾きは $[-1,1]$ の範囲です。垂直線は `swapped == true`、`slope == 0` で表します。両方の向きで最小費用が等しければ `false` を選びます。空列では `cost`、`slope` がともに 0 で、`swapped` は `false` です。

## 使用例

```cpp
const std::array<std::pair<std::int32_t, std::int32_t>, 3> points{{{4, 3}, {1, 1}, {-8, -6}}};
const auto fit = sirkit::l1_origin_line_fit(points);
assert(!fit.swapped && fit.slope == sirkit::Fraction(3, 4));
assert(fit.cost == sirkit::Fraction(1, 4));
```

最適な直線 $y=3x/4$ は $(4,3)$ と $(-8,-6)$ を通ります。残りの $(1,1)$ を $(1,3/4)$ に移せば、距離の総和は $1/4$ です。

## 制約と計算量

点の個数は `INT_MAX` 以下です。検査が有効なとき、これを超えると `std::length_error` を送出します。最小距離の和を既約にした分子が `std::int64_t` に収まらない場合は、検査の設定にかかわらず `std::overflow_error` を送出します。

最悪でも時間と領域はともに $O(n+1)$ です。

[使用例](../Examples/l1_origin_line_fit_example.cpp) ／ [Verify](../Verify/current/submissions/l1_origin_line_fit.cpp)

[アルゴリズム解説](algorithms/l1_origin_line_fit.md)
