# 大きい列の剰余畳み込み

1回のNTTでは収まらない長さの列を分割し、法 `Mod` で畳み込みます。既定の法は `998244353` です。

## `convolution_mod_large<Mod, Root>(a, b, transform_length)`

`a` と `b` は `std::uint32_t` の列です。値を法 `Mod` で割った余りに直し、$c_k=\sum_{i+j=k}a_ib_j\pmod{\mathrm{Mod}}$ を返します。片方が空なら結果も空です。

`Mod` と `Root` の条件は `NTT` と共通です。変換長 `transform_length` は省略すると `NTT<Mod,Root>::max_length()` になり、指定する場合はその上限以下の2以上の2冪とします。変換長を大きくすると、分割数が減り、1回の変換が大きくなります。

| 入力 | 計算量 |
|---|---|
| 片方が定数列 | $O(\lvert a\rvert+\lvert b\rvert)$ 時間、出力を除いて $O(1)$ 追加領域。 |
| 短い方が16要素以下 | $O(\lvert a\rvert\lvert b\rvert)$ 時間。 |
| 長さに大きな差がある | 短い方の長さを $m$、長い方の長さを $n$ として $O(n\log(m+1))$ 時間、出力を除いて $O(m)$ 追加領域。 |
| 結果が1回のNTTに収まる | 通常の畳み込みと同じ。 |
| 8個ずつの係数をまとめて変換する場合 | $O(L\log L)$ 時間、$O(L)$ 領域。 |
| 連続するブロックに分ける場合 | 変換長 $L$、分割数 $P,Q$ に対して $O((P+Q)L\log L+PQL)$ 時間、$O((P+Q)L)$ 領域。 |

結果長が $L$ を超え $4L$ 以下で、両方の列が $L/2$ より長いときは、8個ずつ係数をまとめる変換を使えることがあります。この経路はAVX2対応環境、$L\ge64$、$\mathrm{Mod}<2^{30}$ で、幅 $L/2$ の各ブロックに非ゼロの係数がある場合に選びます。長さに大きな差がある場合は短い方に合わせた変換長を使い、長い方を分割します。連続する係数をブロックに分けて変換する経路では、ゼロだけのブロックの変換を省きます。

```cpp
const std::vector<std::uint32_t> a{1, 2, 3}, b{4, 5};
const auto c = sirkit::convolution_mod_large(a, b); // {4, 13, 22, 15}
```

[使用例](../Examples/large_convolution_example.cpp) ／ [Verify](../Verify/current/submissions/convolution_mod_large.cpp) ／ [NTT](ntt.md)

[アルゴリズム解説](algorithms/large_convolution.md)
