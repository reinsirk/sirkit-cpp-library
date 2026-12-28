# 連続部分列の中央値の順位

非空の連続部分列について、中央値がしきい値以上になる区間数や、中央値を小さい順に並べたときの指定順位の値を求めます。対象は全区間、または長さが指定範囲にある区間です。中央値が同じでも切り出す位置が違えば別々に数えます。

## `SubarrayMedianSide`

- `SubarrayMedianSide::upper` は偶数長の区間で中央 2 要素の大きい方を使います。これが既定値です。
- `SubarrayMedianSide::lower` は小さい方を使います。奇数長ならどちらも中央の値です。

## 共通の引数

- `values` は長さ $n$ を定数時間で取得でき、複数回走査できる範囲です。`std::vector` のほか、配列や `std::list` も使えます。
- 要素としきい値は全順序で比較できるものとします。浮動小数点数では NaN を含めません。以下の計算量は比較とコピーが定数時間の場合です。
- `min_length` と `max_length` を指定すると、両端を含む範囲と $1$ 以上 $n$ 以下の共通部分が対象です。同じ長さを 2 回指定すれば、その長さの区間だけを扱えます。省略すると全ての非空区間が対象です。
- $n\le 2^{32}-1$ で、頻度表の $2n+1$ 要素がコンテナの容量上限に収まる必要があります。どちらかを満たさないときは `std::length_error` を送出します。`SKIP_RUNTIME_CHECKS` を指定してもこの検査は有効です。

## `count_subarray_medians_at_least`

```text
template <detail::SubarrayMedianRange Sequence>
std::uint64_t count_subarray_medians_at_least(
    const Sequence &values, const std::ranges::range_value_t<const Sequence> &threshold,
    SubarrayMedianSide side = SubarrayMedianSide::upper);

template <detail::SubarrayMedianRange Sequence>
std::uint64_t count_subarray_medians_at_least(
    const Sequence &values, const std::ranges::range_value_t<const Sequence> &threshold,
    std::size_t min_length, std::size_t max_length,
    SubarrayMedianSide side = SubarrayMedianSide::upper);
```

中央値が `threshold` 以上の区間数を返します。対象の区間がなければ 0 です。

時間と作業領域は $O(n+1)$ です。長さを 1 通りに固定すると作業領域は $O(1)$ で済みます。

## `kth_subarray_median`

```text
template <detail::SubarrayMedianRange Sequence>
std::optional<std::ranges::range_value_t<const Sequence>> kth_subarray_median(
    const Sequence &values, std::uint64_t rank,
    SubarrayMedianSide side = SubarrayMedianSide::upper);

template <detail::SubarrayMedianRange Sequence>
std::optional<std::ranges::range_value_t<const Sequence>> kth_subarray_median(
    const Sequence &values, std::uint64_t rank,
    std::size_t min_length, std::size_t max_length,
    SubarrayMedianSide side = SubarrayMedianSide::upper);
```

中央値を小さい順に並べて、1 始まりで `rank` 番目の値をコピーして返します。`rank` が 0 または対象の区間数を超えるときは `std::nullopt` です。

時間は $O((n+1)\log(n+2))$、作業領域は $O(n+1)$ です。入力が昇順または降順なら、重複する値があっても $O(n+1)$ 時間で求められます。

## 使用例

```cpp
const std::array values{10, 30, 20};
assert(sirkit::count_subarray_medians_at_least(values, 30) == 3);
assert(sirkit::kth_subarray_median(values, 4) == 30);
assert(sirkit::count_subarray_medians_at_least(values, 30, 2, 3) == 2);
assert(sirkit::kth_subarray_median(values, 2, 2, 3, sirkit::SubarrayMedianSide::lower) == 20);
```

長さ 2 または 3 の区間は `[10, 30]`、`[30, 20]`、`[10, 30, 20]` の 3 個です。上側中央値は順に 30、30、20、下側中央値は 10、20、20 です。

[本体](../Algorithm/Subarray_Median_Order.cpp)・[使用例](../Examples/subarray_median_order_example.cpp)・[AtCoder Verify](../Verify/current/submissions/subarray_median_order.cpp)

[アルゴリズム解説](algorithms/subarray_median_order.md)
