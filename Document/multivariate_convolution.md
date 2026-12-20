# 打ち切り多変数畳み込み

多変数の多項式を掛けて、各変数の次数が指定した範囲に収まる項だけを残します。たとえば $x^2$ または $y^2$ で割り切れる項を捨てて、$1,x,y,xy$ の係数を求めるときは、両方の幅を2にします。

```cpp
const std::vector<std::size_t> dimensions{2, 2};
const std::vector<std::uint32_t> a{1, 2, 3, 4};  // 1 + 2x + 3y + 4xy
const std::vector<std::uint32_t> b{5, 6, 7, 8};  // 5 + 6x + 7y + 8xy
auto c = sirkit::multivariate_convolution(dimensions, a, b);  // {5, 16, 22, 60}
// c[3] は xy の係数。1*8 + 2*7 + 3*6 + 4*5 = 60。
```

## `multivariate_convolution`

```text
std::vector<std::uint32_t> multivariate_convolution(
    std::span<const std::size_t> dimensions, std::span<const std::uint32_t> a,
    std::span<const std::uint32_t> b);
```

- `dimensions[i]` は変数 $x_i$ に残す次数の個数です。幅が $n_i$ なら、次数は $0$ 以上 $n_i$ 未満です。幅1の軸には定数項しかありません。すべての幅を正にし、積 $N$ を $2^{18}$ 以下にしてください。
- `a` と `b` はそれぞれ長さ $N$ の係数列です。先頭の変数から下位桁に割り当てます。$x_0^{i_0}x_1^{i_1}\cdots$ の係数は、0始まりで `i0 + n0*i1 + n0*n1*i2 + …` 番目に置きます。
- 戻り値は入力と同じ並びの長さ $N$ の係数列です。計算は法998244353で行い、入力の係数は事前に剰余を取る必要がありません。入力の配列は変更しません。幅の列が空なら $N=1$ として `a[0]` と `b[0]` を掛けます。

幅が0なら `std::invalid_argument`、積が上限を超えれば `std::length_error` を送出します。通常版では、係数列の長さが合わない場合も `std::invalid_argument` を送出します。

元の軸数を $K$、幅2以上の軸数を1以上に切り上げた値を $D$ として、$O(K+DN(D+\log(N+1)))$ 時間・$O(DN)$ 領域です。軸の数と幅に応じて、二項変換や NTT を自動で使い分けます。

## 参考

[Library Checker 提出 #409673](https://judge.yosupo.jp/submission/409673) を参考に、総次数ごとの積を求める方法と、一部の軸を分けて行の組を列挙する方法を使い分けています。各変換と選択基準は独自に実装しました。

## 同梱の NTT・畳み込み

`NTT<Mod, Root>` の変換・畳み込み・二乗と、自由関数 `ConvolutionMod` も含みます。[NTTとConvolutionModのAPI](ntt.md#api)

[使用例](../Examples/multivariate_convolution_example.cpp) ／ [Verify](../Verify/current/submissions/multivariate_convolution.cpp)

[アルゴリズム解説](algorithms/multivariate_convolution.md)
