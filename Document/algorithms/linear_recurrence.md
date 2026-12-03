# 線形漸化式の仕組み

線形漸化式では、各項が直前の $d$ 項の線形結合で決まります。復元では入力の先頭から値を確認し、現在の式が次の値を外すたびに、以前のずれを起こした式を適切な長さだけ移し、定数倍して差を打ち消します。長さ $L$ の式が位置 $i$ で初めて失敗したとき、そこまで合う別の式には次数が少なくとも $i+1-L$ 必要です。二つの式の差を作ると、最初のずれより前で消えていた項からその下限が得られます。Berlekamp–Massey法は必要なときだけその下限まで式を延ばすので、最短の式が残ります。各位置で係数を高々入力長だけ調べるため、長さ $n$ の復元は $O(n^2)$ 時間です。

漸化式の第 $k$ 項は、母関数 $P(x)/Q(x)$ の係数です。$Q(x)$ を漸化式から作れば、$Q(x)$ と数列の母関数を掛けたとき、次数 $d$ 以上が相殺されて $P(x)$ だけが残ります。$P,Q$ にともに $Q(-x)$ を掛けると分母は偶数次だけになり、$k$ と同じ偶奇の分子の係数だけを取り出して添字を半分にできます。分母の次数を保ったまま $k$ が毎回半分になるので、多項式積の時間を $M(d)$ とすると $O(M(d)(1+\log(k+1)))$ 時間です。

## 参考資料

- [Massey, Shift-register synthesis and BCH decoding](https://www.isiweb.ee.ethz.ch/archive/massey_pub/pdf/BI411.pdf)
- [Bostan–Mori, A Simple and Fast Algorithm for Computing the N-th Term of a Linearly Recurrent Sequence](https://specfun.inria.fr/bostan/BoMo21.pdf)

## マニュアル

- [線形漸化式](../linear_recurrence.md)
- [最短線形漸化式の推定](../pages/berlekamp_massey.md)
