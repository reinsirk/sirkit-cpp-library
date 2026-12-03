# Krawtchouk変換の仕組み

ビット列を一つだけ反転する遷移では、同じ個数の1を持つ状態をまとめると、0と1の個数だけで次の動きが決まります。Walsh–Hadamardの符号をこのグループでまとめた係数が、Krawtchouk変換です。入力位置 $i$ の寄与は $(1-x)^i(1+x)^{n-i}$ です。$i$ 個の位置では選ぶと符号が反転し、残りでは符号が変わらないことを、それぞれの因子が表しています。

全体は $(1+x)^n f((1-x)/(1+x))$ と書けます。分数の置換を、係数の逆順化とTaylor shiftに分ければ、すべての基底多項式を一つずつ展開する必要がありません。Taylor shiftは階乗を使った畳み込みで求められ、残りは各係数を一度ずつ調整するだけです。入力長を $d$ とすると $O(1+d\log(d+1))$ 時間です。

## 参考資料

- [AtCoder Algorithm Lectures 遷移行列の固有関数](https://info.atcoder.jp/entry/algorithm_lectures/eigenfunction)

[Krawtchouk変換](../krawtchouk_transform.md)
