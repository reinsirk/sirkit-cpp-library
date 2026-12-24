# ペアの積の順位

2個の整数を選んでできる積を、すべて列挙せずに調べます。負の整数、0、重複した値も使えます。

## `PairProductOrder`

```text
explicit PairProductOrder(std::span<const std::int64_t> values)
PairProductOrder(std::span<const std::int64_t> left, std::span<const std::int64_t> right)
```

- 1列を渡すと、異なる添字 `i < j` の組が対象です。
- 2列を渡すと、各列から1個ずつ取ります。同じ列を両方に渡すと、同じ添字の組も、左右を入れ替えた組も含みます。

どちらも値が同じでも添字が違えば別の組です。各列の長さは `UINT32_MAX` 以下です。入力の総要素数を $n$ とすると、構築は $O(n+1)$ 時間・領域です。構築後は入力を変更しても結果に影響しません。コピーは独立し、移動元には組が残りません。

例えば `{-2, 0, 5}` と `{-3, 4}` から1個ずつ取ると、積は小さい順に −15, −8, 0, 0, 6, 20 です。

```cpp
const std::vector<std::int64_t> a{-2, 0, 5}, b{-3, 4};
const sirkit::PairProductOrder pairs(a, b);
assert(pairs.size() == 6);
assert(pairs.count_below(0) == 2);
assert(pairs.count_equal(0) == 2);
assert(pairs.kth_smallest_fast(4) == 0);
assert(pairs.kth_largest_fast(2) == 6);
```

## `size` と `empty`

```text
std::uint64_t size() const noexcept
bool empty() const noexcept
```

`size()` は組の総数、`empty()` は組が一つもないかを返します。どちらも $O(1)$ 時間です。1列で要素が1個だけのときも空です。

## `count_below`、`count_at_most`、`count_equal`

```text
std::uint64_t count_below(std::int64_t bound) const noexcept
std::uint64_t count_at_most(std::int64_t bound) const noexcept
std::uint64_t count_equal(std::int64_t value) const noexcept
```

それぞれ積が `bound` 未満、`bound` 以下、`value` と等しい組数を返します。積が `int64_t` の範囲を外れるときも数学的な値で比較します。例えば `count_below(INT64_MIN)` は、積が負の方向にあふれる組の数です。各操作は最悪 $O(n+1)$ 時間、追加領域 $O(1)$ です。

## `kth_smallest`、`kth_largest` と高速版

```text
std::optional<std::int64_t> kth_smallest(std::uint64_t rank) const
std::optional<std::int64_t> kth_largest(std::uint64_t rank) const
std::optional<std::int64_t> kth_smallest_fast(std::uint64_t rank) const
std::optional<std::int64_t> kth_largest_fast(std::uint64_t rank) const
```

`smallest` は小さい方から、`largest` は大きい方から **1始まり** で `rank` 番目の積を返します。`rank == 0` または `rank > size()` なら `std::nullopt` を返します。選んだ積が `int64_t` に収まらないときだけ `std::overflow_error` が発生します。

| 用途 | 操作 | 最悪時間 | 追加領域 |
| --- | --- | --- | --- |
| 一時領域を抑えたい | `kth_smallest`、`kth_largest` | $O(64(n+1))$ | $O(1)$ |
| 要素数の多い列で順位を求めたい | `kth_smallest_fast`、`kth_largest_fast` | $O(n+1)$ | $O(n+1)$ |

省メモリ版は積の値域を二分探索します。高速版は[単調行列の順位選択](sorted_matrix_selection.md)を使い、小さい入力や極端に細長い表などでは二分探索に切り替えます。どちらも順位から答えが0と分かれば $O(1)$ 時間で返します。

[実装](../Algorithm/Pair_Product_Order.cpp)・[使用例の全体](../Examples/pair_product_order_example.cpp)・[1列の検証コード](../Verify/current/submissions/pair_product_order.cpp)・[2列の検証コード](../Verify/current/submissions/pair_product_order_cartesian.cpp)

[アルゴリズム解説](algorithms/pair_product_order.md)
