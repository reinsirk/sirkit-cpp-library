# 平方根の倍数を切り捨てた和

$1$ から $n$ までの整数に $\sqrt a$ を掛け、各項の小数部を切り捨ててから足します。例えば $n=3,\ a=2$ なら、和は $1+2+4=7$ です。切り捨てる位置は整数演算で確定します。

## `sum_floor_sqrt`

```text
constexpr std::uint64_t sum_floor_sqrt(std::uint32_t n, std::uint32_t a)
```

$\displaystyle\sum_{i=1}^n \lfloor i\sqrt a\rfloor$ を返します。和が $2^{64}-1$ を超えると `std::overflow_error` を送出します。

$0\le n,a<2^{32}$ で、どちらかが $0$ なら答えも $0$ です。計算時間は $O(\log(n+2))$、追加領域は $O(1)$ です。

## `sum_floor_sqrt_mod`

```text
constexpr std::uint32_t sum_floor_sqrt_mod(std::uint32_t n, std::uint32_t a, std::uint32_t modulus)
```

同じ和を `modulus` で割った余りを返します。和が64ビットに収まらなくても使えます。法は合成数でもよく、法が $1$ なら答えは $0$ です。

$0\le n,a<2^{32}$、$1\le \mathrm{modulus}<2^{32}$ が条件です。法が $0$ なら `std::invalid_argument` を送出します。計算時間は $O(\log(n+2))$、追加領域は $O(1)$ です。

## 使用例

```cpp
const auto total = sirkit::sum_floor_sqrt(3, 2); // 7
const auto rem = sirkit::sum_floor_sqrt_mod(1'000'000'000, 1'000'000'000, 998244353); // 471707364
```

[実装](../Math/Floor_Sum_Sqrt.cpp) ・ [使用例の全体](../Examples/floor_sum_sqrt_example.cpp) ・ [Verify](../Verify/current/submissions/floor_sum_sqrt.cpp)

有理数を係数に持つ一次式の和には [床関数の和](floor_sum.md) を使えます。

[アルゴリズム解説](algorithms/floor_sum_sqrt.md)
