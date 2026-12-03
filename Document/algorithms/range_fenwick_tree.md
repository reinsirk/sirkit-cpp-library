# RangeFenwickTreeの仕組み

$a_i$ の階差を $d_j$ とすると、$a_i=\sum_{j\le i}d_j$ です。最初の $k$ 要素の和で、階差 $d_j$ は $k-j$ 回足されます。したがって前方和は $k\sum_{j<k}d_j-\sum_{j<k}j d_j$ で、この二つの和を別々の Fenwick 木で保持します。

範囲 $[l,r)$ に増分を足すときは、階差の $l$ を増やし、列内であれば $r$ を減らせば広げた増分がそこで打ち消されます。区間和は二つの前方和の差です。必要な Fenwick 木の更新・照会が一操作につき定数回なので対数時間です。階差列と重み付き階差列を一括構築する際は、各セルを親へ一度ずつ渡すので $O(n+1)$ です。

[AC LibraryのFenwick Tree](https://atcoder.github.io/ac-library/production/document_ja/fenwicktree.html)

[ライブラリの使い方](../range_fenwick_tree.md)
