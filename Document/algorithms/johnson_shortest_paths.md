# Johnson 法による全点対最短路のアルゴリズム

負辺を含む疎グラフの全点対最短距離を、Dijkstra 法を使って求めます。

仮想始点からの最短距離 $h(v)$ を Bellman–Ford 法で計算し、各辺 $u\to v$ の重みを $w+h(u)-h(v)$ に変えます。距離の三角不等式により重みは非負です。歩道では補正項が相殺して始点と終点の差だけが残るため、同じ点対の歩道の順序は変わりません。Dijkstra 法の結果に逆向きの補正をして、元の距離を復元します。

## 計算量

準備の緩和は最悪 $O(n(n+m))$。その後各始点でヒープを使う探索を1回ずつ行い、$O(n(n+m\log(m+1)))$ 時間です。1行ずつ返すため全行列を保持する必要はありません。

## 参考資料

- [D. B. Johnson, *Efficient Algorithms for Shortest Paths in Sparse Networks* (1977)](https://doi.org/10.1145/321992.321993)
- [R. Bellman, *On a Routing Problem* (1958)](https://doi.org/10.1090/qam/102435)

[マニュアルに戻る](../johnson_shortest_paths.md)
