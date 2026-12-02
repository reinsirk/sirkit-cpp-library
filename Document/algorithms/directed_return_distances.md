# 各頂点から出発して戻る最短距離のアルゴリズム

各頂点を出発し、1本以上の辺を使って同じ頂点に戻る最短距離を求めます。

戻る歩道にある頂点はすべて出発点と相互に到達できるので、同じ強連結成分の外へ出る必要はありません。成分内で始点から各頂点への最短距離を求め、始点に入る辺の費用を最後に足します。どの戻り歩道にも最後の辺が1本あり、それ以前を最短路に取り替えられるため最小値が答えです。成分の形が単一の有向閉路なら各頂点から同じ辺を一周するのが最短です。

## 計算量

強連結成分分解は $O(n+m)$。残りは成分 $c$ ごとに $n_c$ 回の Dijkstra 法を行い、時間は $O(n+m+\sum_c n_c m_c\log(m_c+1))$、領域は $O(n+m)$ です。

## 参考資料

- [E. W. Dijkstra, *A Note on Two Problems in Connexion with Graphs* (1959)](https://doi.org/10.1007/BF01386390)
- [R. E. Tarjan, *Depth-First Search and Linear Graph Algorithms* (1972)](https://doi.org/10.1137/0201010)

[マニュアルに戻る](../directed_return_distances.md)
