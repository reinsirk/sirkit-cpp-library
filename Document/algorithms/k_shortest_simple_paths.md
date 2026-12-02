# K 本の最短単純路のアルゴリズム

頂点を二度通らない単純路を、距離の短い順に列挙します。

Yen 法では、確定済みの路の接頭辞はそのままにし、次の1辺だけを別の選択肢に変えます。接頭辞内の頂点は再訪させず、同じ接頭辞を持つ確定済みの路の次の辺も禁止してから、残りの最短路を求めます。未確定の路はどれも確定済みの路のいずれかと最初に分岐する位置を持つので、この分類の各最短候補を管理すれば次の路を取り出せます。

## 計算量

$k$ 回までの確定ごとに経路上の高々 $n$ 点で Dijkstra 法を行い、候補の照合と順序付けも行います。その費用を合わせた実装の上界は $O(kn(n+m\log(m+1)+n\log(k+1)+k))$ 時間です。

## 参考資料

- [J. Y. Yen, *Finding the K Shortest Loopless Paths in a Network* (1971)](https://doi.org/10.1287/mnsc.17.11.712)
- [E. W. Dijkstra, *A Note on Two Problems in Connexion with Graphs* (1959)](https://doi.org/10.1007/BF01386390)

[マニュアルに戻る](../k_shortest_simple_paths.md)
