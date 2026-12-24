# 形式的冪級数の合成・逆合成・冪の射影

法 $998244353$ で $f(g(x))$ を計算したり、逆に $f(g(x))=x$ を満たす $g$ を求めたりできます。$g$ の各冪から同じ次数の係数を取り出すときは、冪の射影（Power Projection）を使います。

引数の [`FormalPowerSeries`](formal_power_series.md) には定数項から次数順に係数を並べます。足りない係数は 0 として扱います。どの関数も入力を変更しません。

## `fps_compose`

```text
FormalPowerSeries fps_compose(const FormalPowerSeries &outer,
                              const FormalPowerSeries &inner, std::size_t precision)
```

`outer` を $f$、`inner` を $g$ として、$f(g(x))$ の定数項から $N-1$ 次までの係数を返します。`precision` には欲しい係数の個数 $N$ を渡します。

```cpp
const sirkit::FormalPowerSeries f{2, 3, 1}; // 2 + 3x + x²
const sirkit::FormalPowerSeries g{0, 1, 1}; // x + x²
const auto h = sirkit::fps_compose(f, g, 4); // {2, 3, 4, 2}
```

$N=0$ では空を返します。$N>2^{18}$ では `std::length_error`、$1\le N\le 2^{18}$ で $g(0)\ne 0$ なら `std::invalid_argument` を送出します。有限多項式で $g(0)\ne 0$ の場合は [`multivariate_fps_compose`](multivariate_fps_composition.md) を幅 $1\le N\le 2^{18}$ の 1 変数で使えます。

時間は $O(N\log^2(N+1))$、追加領域は $O(N\log(N+1))$ です。

## `fps_compositional_inverse`

```text
FormalPowerSeries fps_compositional_inverse(const FormalPowerSeries &value,
                                            std::size_t precision)
```

`value` を $f$、`precision` を $N$ として、$g(0)=0$ かつ $f(g(x))\equiv x \pmod{x^N}$ を満たす $g$ の先頭 $N$ 項を返します。

```cpp
const sirkit::FormalPowerSeries f{0, 1, -1}; // x − x²
const auto g = sirkit::fps_compositional_inverse(f, 5); // {0, 1, 1, 2, 5}
const auto x = sirkit::fps_compose(f, g, 5);            // {0, 1, 0, 0, 0}
```

$N=0$ では空を返します。$N>2^{18}$ では `std::length_error` を送出します。$1\le N\le 2^{18}$ のとき、$f$ は定数項が 0 で一次係数が 0 以外である必要があります。この条件を満たさないと `std::invalid_argument` を送出します。

時間は $O(N\log^2(N+1))$、追加領域は $O(N)$ です。

## `fps_power_projection`

```text
FormalPowerSeries fps_power_projection(const FormalPowerSeries &value,
                                       const FormalPowerSeries &weight,
                                       std::size_t degree, std::size_t count)
```

`value` を $g$、`weight` を $w$ として、`degree` に取り出す次数 $d$、`count` に求める個数 $C$ を渡します。結果の $k$ 番目は $[x^d]w(x)g(x)^k$ です。$0$ 乗から始めるので、先頭は $w$ 自身の $d$ 次係数です。$g$ の定数項は任意です。

```cpp
// (1 + 2x + x²)(2 + x)^k の x² の係数を k = 0, 1, 2, 3 について求める。
const auto a = sirkit::fps_power_projection({2, 1}, {1, 2, 1}, 2, 4); // {1, 4, 13, 38}
```

$C=0$ では空を返します。$C>0$ のとき、$d\ge 2^{18}$ または $C>2^{18}$ なら `std::length_error` を送出します。

$D=d+1$ として、時間は $O(D\log^2(D+1)+C\log(C+1))$、追加領域は $O(D+C)$ です。

[使用例](../Examples/fps_composition_example.cpp) ／ [合成の Verify](../Verify/current/submissions/composition_of_formal_power_series_large.cpp) ／ [逆合成の Verify](../Verify/current/submissions/compositional_inverse_of_formal_power_series_large.cpp) ／ [射影の Verify](../Verify/current/submissions/fps_power_projection_abc439_g.cpp) ／ [Kinoshita–Li の論文](https://arxiv.org/abs/2404.05177)

[アルゴリズム解説](algorithms/fps_composition.md)
