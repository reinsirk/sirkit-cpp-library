# CompressedFenwickTree2Dの仕組み

点が散在するとき、座標の最大値に比例する表は大きくなります。そこで $x$ 軸を順位に直し、各 Fenwick 木のセルに、そのセルに届く登録点の $y$ 座標だけをまとめます。登録点を更新するときは $x$ の更新経路を上がり、それぞれの $y$ の小さな Fenwick 木へ加算します。

接頭長方形の $x$ 側は Fenwick 木のセルで重なりなく分かれます。各セルで $y$ の上限未満の和を取って足せば接頭長方形の和が得られます。一般の長方形は四つの接頭長方形を包除します。点が登録される外側のセルは一つにつき $O(\log(n+1))$ 個なので前処理と領域は $O(n\log(n+1)+1)$、一つの操作で二軸とも対数回進むため $O(\log^2(n+1)+1)$ です。

[AC LibraryのFenwick Tree](https://atcoder.github.io/ac-library/production/document_ja/fenwicktree.html)

[ライブラリの使い方](../compressed_fenwick_tree_2d.md)
