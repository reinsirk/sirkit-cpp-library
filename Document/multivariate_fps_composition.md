# 多変数形式的冪級数の合成

一変数多項式 $F$ に、多変数形式的冪級数 $G$ を代入します。例えば $x$ は1次まで、$y$ は2次まで残すには、幅に `{2, 3}` を指定します。$x^2$ や $y^3$ を因数に持つ項はすべて消えます。

```cpp
const std::vector<std::size_t> dimensions{2, 3};
const std::vector<std::uint32_t> outer{1, 0, 1};          // F(t) = 1 + t^2
const std::vector<std::uint32_t> inner{1, 1, 2, 0, 0, 0}; // G = 1 + x + 2y
auto h = sirkit::multivariate_fps_compose(dimensions, outer, inner);
// h = {2, 2, 4, 4, 4, 0}。順に 1, x, y, xy, y^2, xy^2 の係数。
```

## `multivariate_fps_compose`

```text
std::vector<std::uint32_t> multivariate_fps_compose(
    std::span<const std::size_t> dimensions,
    std::span<const std::uint32_t> outer,
    std::span<const std::uint32_t> inner);
```

$F(G)$ の係数を法 $998244353$ で求めます。入力は変更しません。係数は `uint32_t` に収まれば、あらかじめ剰余を取らずに渡せます。

- `dimensions` は各変数の幅です。第 $i$ 変数の幅を $n_i$ とすると、次数 $0$ から $n_i-1$ までを残します。各幅は正、積 $N=\prod_i n_i$ は $2^{18}$ 以下とします。幅の順序は任意です。
- `outer` は定数項から順に並べた $F$ の係数 $M$ 個です。$M\le 2^{18}$ で、空列なら零多項式です。$G$ の定数項が0でないとき、$F$ の高次の項も結果に影響するため、全係数を渡してください。
- `inner` は $G$ の係数 $N$ 個です。$x_0^{e_0}x_1^{e_1}x_2^{e_2}\cdots$ の係数は0始まりで `e0 + n0*e1 + n0*n1*e2 + …` 番目に置きます。先頭が定数項です。
- 戻り値は `inner` と同じ順序の係数 $N$ 個です。幅1の変数は計算に影響しません。`dimensions` が空のときは $N=1$ で、`inner[0]` を $F$ に代入した値を1個だけ返します。

幅が0のときや `inner` の長さが $N$ と異なるときは `std::invalid_argument`、$M$ または $N$ が上限を超えるときは `std::length_error` を送出します。

`dimensions` の長さを $K$ として、時間は $O(K+M\log(M+1)+N\log^2(N+1))$、追加領域は $O(M+N\log(N+1))$ です。

## 関連する操作

積だけを求めるときは同梱の [`multivariate_convolution`](multivariate_convolution.md) を使えます。係数の順序は同じです。[NTTと一変数の畳み込み](ntt.md#api) も含みます。

[使用例](../Examples/multivariate_fps_composition_example.cpp) ／ [Verify](../Verify/current/submissions/multivariate_fps_composition.cpp) ／ [Xmas Contest 2024 C](https://atcoder.jp/contests/xmascon24/tasks/xmascon24_c)

[アルゴリズム解説](algorithms/multivariate_fps_composition.md)
