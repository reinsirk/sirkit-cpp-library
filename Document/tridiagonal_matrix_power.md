# 三重対角行列を累乗したときの第0列

状態 $i$ から1回で移れる先が $i-1,i,i+1$ に限られ、遷移の重みが毎回同じときに使えます。状態0から出発し、指定した回数の遷移の後で各状態に到達する経路の重みの総和を求めます。

## tridiagonal_power_first_column

```text
std::vector<std::uint32_t> sirkit::tridiagonal_power_first_column(
    std::uint64_t exponent,
    std::span<const std::int64_t> lower,
    std::span<const std::int64_t> diagonal,
    std::span<const std::int64_t> upper)
```

`exponent` を $k$ として、三重対角行列 $T$ の $k$ 乗の第0列を返します。各成分は $998244353$ で割った非負の余りです。

$T_{i,j}$ を状態 $j$ から $i$ への遷移の重みとし、経路に沿ってこれらを掛け合わせます。負の重みも使えます。行番号と列番号は0始まりです。

- `diagonal[i]` は $T_{i,i}$ です。この列の長さを $n$ とします。
- `lower[i]` は $T_{i+1,i}$、`upper[i]` は $T_{i,i+1}$ です。どちらの長さも $\max(0,n-1)$ とします。
- $n=0$ なら空の列を返します。$n>0$ かつ $k=0$ なら、先頭だけが1でほかが0の列を返します。

列の長さが条件に合わないと `std::invalid_argument` を送出します。$s=\min(n,k+1)$ が $2^{20}$ を超えると `std::length_error` を送出します。下対角に0があってもこの上限は変わりません。`SKIP_RUNTIME_CHECKS` を定義しても両方の検査を行います。

時間計算量は $O(n+s\log(s+1)(\log(s+1)+\log(k+2)))$、使用領域は $O(n+s(\log(s+1)+\log(k+2)))$ です。上対角がすべて0で主対角が一定なら、$O(n+\log(k+2))$ 時間で求められます。

## 使用例

すべての成分が1の $2\times 2$ 行列では、2回の遷移でどちらの状態にも2通りの経路で到達できます。

```cpp
const std::array<std::int64_t, 1> lower{1}, upper{1};
const std::array<std::int64_t, 2> diagonal{1, 1};
const auto column = sirkit::tridiagonal_power_first_column(2, lower, diagonal, upper);
// column は {2, 2}
```

[実行できる使用例](../Examples/tridiagonal_matrix_power_example.cpp) ／ [Verify](../Verify/current/submissions/tridiagonal_matrix_power_arc228_e.cpp) ／ [同梱の連続線形漸化式](consecutive_linear_recurrence.md) ／ [同梱のNTT](ntt.md)

[アルゴリズム解説](algorithms/tridiagonal_matrix_power.md)
