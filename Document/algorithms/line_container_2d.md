# 2次元の内積最適化の仕組み

点 $(p,q)$ に対する照会を $ap+bq$ の最大・最小とします。$b\ne 0$ ならこれは $b(p(a/b)+q)$ です。各点を直線の傾き $p$ と切片 $q$ に対応させ、横座標 $a/b$ の包絡線を求めれば、内積を最適化する元の点も分かります。$b$ が負なら最大・最小を入れ替えてから掛け算します。$b=0$ の場合は $p$ の両端だけで答えが出ます。

包絡線では一度除かれた直線が後の追加で有利にならないため、点の挿入に伴う削除は総追加数以下です。平衡木で傾き順の変更や担当範囲の検索を行い、包絡線の本数の上界 $h$ に対して挿入は償却 $O(\log(h+1))$、一照会は $O(\log(h+1))$ です。

[参考実装のLineContainer](https://github.com/kth-competitive-programming/kactl/blob/main/content/data-structures/LineContainer.h)

[ライブラリの使い方](../line_container_2d.md)
