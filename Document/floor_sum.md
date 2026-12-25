# 床関数の和

[Floor_Sum.cpp](../Math/Floor_Sum.cpp) では `i = 0, …, n-1` について、一次式 `a*i+b` を `m` で割った商と余りを扱います。

- 切り下げた商 `floor((a*i+b)/m)` の和には `sum_floor_linear` を使います。例えば、各行の長さが一次式で変わる格子点の個数を数えられます。
- 添字で重み付けした和や二乗和も求めるなら [floor_sum_moments](floor_sum_moments.md) です。和はどちらの関数も $2^{64}$ を法とし、`sum_floor_linear` は符号付き、`floor_sum_moments` は符号なしの64ビット整数で返します。
- 余りの最小値は `min_of_mod_of_linear` で求めます。

```cpp
assert(sirkit::sum_floor_linear(4, 3, 2, 1) == 4); // 0 + 1 + 1 + 2
const auto result = sirkit::floor_sum_moments(4, 3, 2, 1);
assert(result.index_weighted == 9); // 0*0 + 1*1 + 2*1 + 3*2
assert(result.sum_of_squares() == 6); // 0 + 1 + 1 + 4
assert(sirkit::sum_floor_linear(2, 3, -1, 0) == -1); // 0 + (-1)
assert(sirkit::min_of_mod_of_linear(4, 7, 2, 3) == 0); // 3, 5, 0, 2
```

## `sum_floor_linear`

```text
std::int64_t sum_floor_linear(std::int64_t n, std::int64_t m,
                       std::int64_t a, std::int64_t b);
```

`0 ≤ n < 2^32`、`1 ≤ m < 2^32`。負の `a`、`b` も指定でき、各項は負の無限大へ丸めます。和は `2^64` を法とし、符号付き64ビット整数で返します。時間は `O(log(m+1))`、追加領域は `O(1)` です。

## `min_of_mod_of_linear`

```text
std::int64_t min_of_mod_of_linear(std::int64_t n, std::int64_t m,
                                  std::int64_t a, std::int64_t b);
```

`i = 0, …, n-1` での `(a*i+b) mod m` の最小値を返します。余りは0以上 `m` 未満です。`1 ≤ n < 2^32`、`1 ≤ m < 2^32` で、`a` と `b` は負でも構いません。時間は `O(log(m+1))`、追加領域は `O(1)` です。

[使用例](../Examples/floor_sum_example.cpp) ／ [和のVerify](../Verify/current/submissions/floor_sum.cpp) ／ [最小値のVerify](../Verify/current/submissions/min_of_mod_of_linear.cpp)

参考 [AC Library の仕様](https://atcoder.github.io/ac-library/production/document_ja/math.html) ／ [Nyaan](https://nyaannyaan.github.io/library/math/floor-sum.hpp)

[アルゴリズム解説](algorithms/floor_sum.md)
