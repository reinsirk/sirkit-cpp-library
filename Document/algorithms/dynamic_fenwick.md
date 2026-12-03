# 動的Fenwick Treeの仕組み

長さの大きな零配列に点更新を加える際、未更新の場所まで配列で確保するとメモリを使い過ぎます。Fenwick 木で更新が届くセルだけを保存し、照会で未保存のセルは零とみなせば、通常の Fenwick 木と同じ接頭和が得られます。区間を重なりなく分ける方法も、二つの接頭和の差を取る方法も同じです。

実装は加算の分布に合わせて少数点の列や木などを使い、領域が密になれば配列へ移す場合があります。通常の Fenwick 経路が $O(\log(n+1))$ 個のセルを通るため、セルの保存・検索や保持形式の切り替えを含む通常操作は期待償却 $O(\log(n+1))$ です。構築時には零のセルを実体化せず、読み取りで新しいセルは増えません。

[AC LibraryのFenwick Tree](https://atcoder.github.io/ac-library/production/document_ja/fenwicktree.html)

[ライブラリの使い方](../dynamic_fenwick.md)
