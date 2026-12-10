# 多項式のシフトの重み付き和

一つの多項式を複数の量だけ平行移動し、それぞれに重みを掛けてから足し合わせます。係数は定数項から順に並べ、計算には法 $998244353$ を使います。

## weighted_taylor_shifts

```text
template <std::integral Shift, std::integral Weight>
FormalPowerSeries weighted_taylor_shifts(const FormalPowerSeries& f,
                                         const std::vector<Shift>& shifts,
                                         const std::vector<Weight>& weights);
```

$\sum_i \mathrm{weights}_i\, f(x+\mathrm{shifts}_i)$ の係数列を返します。`shifts[i]` と `weights[i]` を組として使うので、ベクトルの長さが異なれば `std::invalid_argument` です。負のシフト・重みも法で正規化され、同じシフトが複数あればそれぞれの寄与が足されます。

戻り値は `f.size()` 個の係数を持ちます。項の打ち消しで最高次係数が0になった場合もこの長さで返ります。シフト列が空なら同じ長さの零列、`f` が空なら空列です。係数数は $2^{22}$ 以下です。

シフト数を $m$、係数数を $d$ とすると、$O((m+d+1)\log^2(m+d+2))$ 時間・$O(m+d+1)$ 領域です。

## 使用例

```cpp
const sirkit::FormalPowerSeries f{0, 0, 1};
const auto sum = sirkit::weighted_taylor_shifts(f, std::vector{-1, 1},
                                                   std::vector{1, 1});
assert((sum == sirkit::FormalPowerSeries{2, 0, 2}));
```

$(x-1)^2+(x+1)^2=2x^2+2$ なので、1次の係数だけ打ち消されます。

[使用例](../Examples/weighted_taylor_shifts_example.cpp)・[Verify](../Verify/current/submissions/weighted_taylor_shifts_yuki3793.cpp)

[アルゴリズム解説](algorithms/polynomial_moments.md)
