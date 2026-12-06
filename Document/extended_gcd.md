# 拡張ユークリッドの互除法

2整数の最大公約数と、その最大公約数を線形結合で表す Bézout 係数を求めます。一次不定方程式の整数解を組み立てるときに使えます。

## `extended_gcd`

```text
struct ExtendedGcdResult {
    std::uint64_t gcd;
    std::int64_t x, y;
};

constexpr ExtendedGcdResult extended_gcd(std::int64_t a, std::int64_t b) noexcept;
```

$ax+by=\gcd(a,b)$ を満たす係数を一組返します。負数と `INT64_MIN` を渡せます。最大公約数が $2^{63}$ になる場合もあるため、`gcd` は符号なしです。両方が0なら `{0, 0, 0}` を返します。

$m=\min(|a|,|b|)$ に対し $O(1+\log(m+1))$ 時間・$O(1)$ 領域です。

```cpp
const auto [gcd, x, y] = sirkit::extended_gcd(30, -18);
assert(gcd == 6 && 30 * x - 18 * y == 6);
```

[使用例](../Examples/extended_gcd_example.cpp) ／ [Verify](../Verify/current/submissions/extended_gcd_abc340_f.cpp)

[アルゴリズム解説](algorithms/extended_gcd.md)
