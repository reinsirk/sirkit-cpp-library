# 線形漸化式の連続項の仕組み

次数 $d$ の漸化式を母関数 $P/Q$ へ書き換えると、問題は第 $k$ 項から始まる連続した係数の取り出しになります。$Q(x)Q(-x)$ は偶数次だけを含むため、係数の偶数側または奇数側に絞って添字を半分へ移せます。分子にも $Q(-x)$ を掛けているので、分数として表す数列は変わりません。

同じ長さの窓ごとに第 $k$ 項抽出を繰り返す代わりに、添字を絞る段階の分母を共有します。分母を使う段階は $O(\log(k+2))$ 回で、各段は長さ $O(d)$ の積です。最後は連続した $M$ 項を長さ $O(d+M)$ の級数の積で取り出すため、時間は $O(d\log(d+1)\log(k+2)+(d+M)\log(d+M+1))$ です。

## 参考資料

- [Bostan–Mori, A Simple and Fast Algorithm for Computing the N-th Term of a Linearly Recurrent Sequence](https://arxiv.org/abs/2008.08822)

[線形漸化式の連続項](../consecutive_linear_recurrence.md)
