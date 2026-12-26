# 和が指定値になる3要素の探索（3SUM）

整数列から、和が目標値になる3個を選びます。同じ値を複数回選ぶには、その個数分の要素が必要です。

```cpp
const std::array<std::int64_t, 5> a{4, -2, 7, 4, 9};
const auto indices = sirkit::three_sum_indices(a, 6);
assert((indices && *indices == std::array<std::size_t, 3>{0, 1, 3}));
assert(!sirkit::has_three_sum(a));  // 和が0になる組はない
```

どちらの関数も入力を変更しません。値と目標値は `std::int64_t` の全範囲で指定でき、途中の和がこの範囲を超えても正しく比較します。以下の $n$ は要素数、$d$ は異なる値の個数、$W$ は最大値と最小値の差です。空列では $W=0$ とします。

## `three_sum_indices`

```text
std::optional<std::array<std::size_t, 3>> three_sum_indices(std::span<const std::int64_t> values, std::int64_t target = 0)
```

`values[i] + values[j] + values[k]` が `target` に等しくなる、0始まりの添字 `i < j < k` を1組返します。解が複数あるときにどの組を選ぶかは未指定です。要素数が3未満の場合を含め、解がなければ `std::nullopt` を返します。

最悪 $O(n+d^2+1)$ 時間です。$W<2^{22}$ なら $O(n+(W+1)\log(W+2))$ 時間でも抑えられます。追加領域は $O(n+1)$ で、畳み込みを使う場合はさらに $O(W+1)$ です。

## `has_three_sum`

```text
bool has_three_sum(std::span<const std::int64_t> values, std::int64_t target = 0)
```

異なる3添字の値の和を `target` にできれば `true`、できなければ `false` を返します。目標値を省略すると和が0になる組を探します。

添字の復元を省きます。最悪 $O(n+d^2+1)$ 時間、$W<2^{22}$ なら $O(n+(W+1)\log(W+2))$ 時間でも抑えられます。追加領域は `three_sum_indices` と同じです。

同梱の [`NTT` と `ConvolutionMod`](ntt.md)、[`RadixSort`、`RadixSortWorkspace`、`RadixSortOrder`](radix_sort.md) も利用できます。

[実装](../Algorithm/Three_Sum.cpp)・[使用例の全体](../Examples/three_sum_example.cpp)・[検証コード](../Verify/current/submissions/three_sum_tessoku_b03.cpp)

[アルゴリズム解説](algorithms/three_sum.md)
