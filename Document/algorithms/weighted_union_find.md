# 重み付きUnion Findの仕組み

各頂点の本当の値を直接決めなくても、親との相対差を持てば、同じ成分の二頂点の差を求められます。根からの道にある差を足した値を $p(v)$ とすると、制約 $b-a=w$ が同じ成分に入った場合は $p(b)-p(a)$ が $w$ に等しいかを確かめます。根の絶対値は共通なので差を取ると消えます。

根が異なる場合、$b$ の根を $a$ の根につなぐなら、新しい差は $w+p(a)-p(b)$ です。この式を満たすよう二成分の相対位置を決めれば、元の制約を保ちながら新しい制約が成り立ちます。経路圧縮で途中の親を省く際は、対応する道上の差を足します。親一辺での処理が定数回なので、通常の Union Find と同じ償却 $O(\alpha(n+1))$ です。

[AC LibraryのDisjoint Set Union](https://atcoder.github.io/ac-library/production/document_ja/dsu.html)

[ライブラリの使い方](../weighted_union_find.md)
