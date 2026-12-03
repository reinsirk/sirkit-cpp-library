# 重み付き Wavelet Matrixの仕組み

区間の中でキーが閾値より小さい要素を数え、付随する重みも合計します。Wavelet Matrix と同じくキーを順位に圧縮して、上位ビットから 0 と 1 へ安定分割します。要素を並べ直すときは重みも一緒に移し、各段で重みの前方和を保存します。

照会で止まっている区間から 0 側へ行く要素は、分割後も一つの区間になります。閾値のビットが 1 ならそれらはすべて閾値未満なので、個数に区間長、重みに二つの前方和の差を足してから 1 側へ進みます。キーの種類を $\sigma$ とすると段数は $B=\lceil\log_2\sigma\rceil$、一段の判定は定数時間なので $O(1+B)$ です。キー範囲が下限と上限で指定された場合は閾値照会二回の差を取り、元の位置区間の全重みは元の順序の前方和だけから取得できます。

[AtCoder公式講座のWavelet Matrix](https://info.atcoder.jp/entry/algorithm_lectures/wavelet_matrix_basic)

[ライブラリの使い方](../weighted_wavelet_matrix.md)
