# 動的Union Findの仕組み

頂点のキーを配列の添字へ直に使えないときは、ハッシュ表に現れたキーだけの情報を置きます。初対面のキーから始める探索では、そのキーを一要素の成分として登録します。代表をたどる親の連鎖が表の参照に変わるだけで、各木と連結成分との対応は通常の Union Find と同じです。

小さい木の根を大きい木の根へ結び、探索で通った親は代表へ付け替えます。後の探索経路が短くなり、親をたどる回数は通常の Union Find の償却評価と同じです。ハッシュ表参照が期待定数時間なら、登録したキー数 $N$ に対する連結操作は期待償却 $O(\alpha(N))$、領域は $O(N)$ です。全成分を出力する場合は各キーの代表を調べます。

[AC LibraryのDisjoint Set Union](https://atcoder.github.io/ac-library/production/document_ja/dsu.html)

[ライブラリの使い方](../dynamic_union_find.md)
