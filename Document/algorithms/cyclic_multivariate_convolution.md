# 多次元巡回畳み込みの仕組み

各軸の長さで添字の和を折り返す畳み込みは、多項式の積を、軸 $i$ ごとに $x_i^{N_i}=1$ と置くことと同じです。$N_i$ 乗根で評価すれば、次数を $N_i$ だけ増やしても値が同じなので、折り返すべき項が同じ係数へ入ります。各軸の相異なる根の直積で評価して点ごとに掛け、逆変換すると目的の係数に戻ります。

長さ $N_i$ の変換を軸方向に $N/N_i$ 本実行します。任意長の変換は、指数の積を平方の差で表して一次元の畳み込みに帰着できます。したがって軸あたり $O(N\log(N_i+1))$ 時間です。長さ1の軸は変換を省き、残りの $\sum_i\log N_i=\log N$ と軸の確認を合わせて $O(K+N\log(N+1))$ 時間になります。

## 参考資料

- [Bluestein, A Linear Filtering Approach to the Computation of Discrete Fourier Transform](https://doi.org/10.1109/TAU.1970.1162132)

[多次元巡回畳み込み](../cyclic_multivariate_convolution.md)
