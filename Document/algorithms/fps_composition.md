# 形式的冪級数の合成・逆合成・Power Projectionの仕組み

合成 $f(g(x))$ は $f$ の係数を重みにして、$1,g,g^2,\ldots$ を足す操作です。$g(0)=0$ なら第 $k$ 冪は少なくとも $k$ 次なので、指定精度以上の冪は捨てられます。列 $g(x)^k$ を二変数でまとめると $\sum_{k\ge0}g(x)^k y^k=1/(1-yg(x))$ です。Power Projectionはこの式に重みを掛け、$x$ のある次数を固定して各 $y^k$ の係数を求める問題です。合成は、この係数取り出しを転置した線形計算として扱えます。

分母の $x$ を $-x$ に替えた式を掛けて偶数次にすると、必要な偶奇だけを取り出して $x$ 側の次数を半分にできます。この時点でも分数の値は同じです。Kinoshita–Liの方法では $x$ 側を縮めながら $y$ 側を広げ、各段で必要な係数だけを高速な畳み込みで処理します。逆合成はLagrange反転でPower Projectionに帰着し、一次係数が非零であれば逆写像が一意に決まります。

精度 $N$ の合成では、各段の長さ $O(N)$ の畳み込みが $O(N\log(N+1))$ 時間で、段数が $O(\log(N+1))$ です。Power Projectionで定数項が非零の場合は、定数を分離し、最後に二項展開で戻します。

## 参考資料

- [Kinoshita–Li, Power Series Composition in Near-Linear Time](https://arxiv.org/abs/2404.05177)

[形式的冪級数の合成・逆合成・Power Projection](../fps_composition.md)
