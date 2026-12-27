# 畳み込みを含む連立漸化式

複数の数列について、各時刻の値が過去の値の重み付き和で決まる漸化式を解きます。重みは遷移と時間差で決まります。例えば所要時間ごとに道路の本数が違うグラフで、各地点にちょうど $t$ 分で着く歩き方を全時刻について数えられます。

## `ConvolutionTransition`

```text
struct ConvolutionTransition {
    std::size_t from, to, kernel;
};
```

`from` 番の列から `to` 番の列に、`kernel` 番の係数列を使って値を伝えます。添字は全て $0$ 始まりです。自己遷移を指定できます。同じ遷移を複数回渡すと、その回数だけ加算します。係数列は複数の遷移で共有できます。

## `convolution_recurrence`

```text
std::vector<std::vector<std::uint32_t>> convolution_recurrence(
    std::vector<std::vector<std::uint32_t>> base,
    const std::vector<std::vector<std::uint32_t>>& kernels,
    const std::vector<ConvolutionTransition>& transitions)
```

`base` に各列の各時刻で加える値を渡します。全ての列の長さを同じ $T$ にしてください。戻り値 $x$ は `base` と同じ形で、$0\le t<T$ について次の式を満たします。計算は全て $998244353$ を法とし、入力には `std::uint32_t` の全範囲を使えます。

$$
x_v[t]=b_v[t]+\sum_{(u,v,k)}\sum_{d=1}^{t} x_u[t-d]\,w_k[d-1].
$$

$b_v$ は `base[v]`、$w_k$ は `kernels[k]` です。外側の和は `to` が $v$ の全遷移を対象にします。**係数列の先頭は 1 時刻前に掛ける値です。** 係数列の長さは列ごとに自由で、足りない分は $0$ とみなします。空列も使えます。時刻 $0$ の答えは `base` の先頭の値を法で割った余りです。

- $T$ が $2^{23}$ を超えると `std::length_error` を送出します。
- `base` の列の長さが異なると `std::invalid_argument`、遷移の添字が範囲外なら `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義するとこの 2 つの検査を省きます。

列の数を $V$、係数列の数を $K$、遷移の数を $M$ とすると、時間は $O(1+(V+K+M)(T+1)\log^2(T+2))$、領域は $O(1+(V+K)(T+1)+M)$ です。

## 使用例

最初の列は $1,1,2,3,5,8$ と続きます。次の列には最初の列の 1 時刻前の値を 2 倍して加えます。

```cpp
auto x = sirkit::convolution_recurrence(
    {{1, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}},
    {{1, 1}, {2}},
    {{0, 0, 0}, {0, 1, 1}});
std::cout << x[0][5] << ' ' << x[1][5] << '\n'; // 8 10
```

[実装](../Math/Convolution_Recurrence.cpp) ・ [使用例の全体](../Examples/convolution_recurrence_example.cpp) ・ [Verify](../Verify/current/submissions/convolution_recurrence.cpp) ・ [同梱の NTT](ntt.md)

[アルゴリズム解説](algorithms/convolution_recurrence.md)
