# UnionFindOrderStatisticsの仕組み

頂点に固定したラベルを順位へ圧縮し、各連結成分にラベルの個数を数える疎なセグメント木を持たせます。左右の個数を足せば大きな区間の個数になり、左の個数を見て進む方向を決めれば順位からラベルへ戻れます。

成分を併合するときは、ラベル範囲が同じ節点同士の個数を足します。一方にしかない枝はまとめて移せるので、両方に存在する枝だけを開きます。両方を開くたびに節点を一つ回収するため、全併合での時間は最初の節点数 $O(n\log(m+1))$ に比例します。異なるラベル数 $m$ に対する照会は一段ずつ降りる $O(\log(m+1))$ に、代表取得の償却 $O(\alpha(n))$ が加わります。

[AC LibraryのDisjoint Set Union](https://atcoder.github.io/ac-library/production/document_ja/dsu.html)

[ライブラリの使い方](../union_find_order_statistics.md)
