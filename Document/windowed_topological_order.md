# 順位に制約のあるトポロジカルソート

`sirkit::windowed_topological_order` は、各頂点を指定された順位の範囲に収め、すべての有向辺に沿って始点が終点より先に来るように並べます。各作業に1単位の時間がかかり、開始可能時刻、締め切り、作業の前後関係が決まっているときに使えます。

```cpp
const sirkit::Graph graph{{2}, {2}, {3}, {}};
std::vector<std::pair<int, int>> windows{{1, 4}, {0, 4}, {0, 4}, {3, 4}};
const auto result = sirkit::windowed_topological_order(graph, windows);
assert(result);
assert((result->order == std::vector{1, 0, 2, 3}));
assert(result->position[0] == 1);

windows[1] = {1, 4};
assert(!sirkit::windowed_topological_order(graph, windows));
```

頂点0と1は頂点2より前に置きます。頂点0は先頭に置けないので、頂点1から始めます。頂点1も先頭に置けなくすると、条件を満たす順序はありません。

## `windowed_topological_order`

```text
std::optional<WindowedTopologicalOrder> windowed_topological_order(
    const Graph &graph, std::span<const std::pair<int, int>> windows);
```

頂点数を $n$、辺数を $m$ とします。頂点番号と順位はどちらも0始まりです。

- `Graph` は `std::vector<std::vector<int>>` です。`graph[u]` に頂点 `u` からの行き先を並べます。多重辺と自己ループも入力できます。
- `windows` は長さ $n$ の列です。`windows[v] = {l, r}` は頂点 `v` を半開区間 $[l,r)$ のどこかに置く指定で、$0\le l\le r\le n$ が必要です。第 $a$ 位から第 $b$ 位までを1始まりで指定する場合は `{a - 1, b}` を渡します。

条件を満たす順序があれば、`WindowedTopologicalOrder` に2つの `std::vector<int>` を格納して返します。

- `order[i]` は順位 `i` に置いた頂点です。
- `position[v]` は頂点 `v` の順位です。辺 `u → v` ごとに `position[u] < position[v]` となります。

複数の解があれば、いずれか1つを返します。順位の制約がなく辞書順最小の解が必要な場合は[トポロジカルソート](topological.md)を使えます。

解がなければ `std::nullopt` を返します。閉路や空区間 $[l,l)$ がある場合も含みます。頂点数が0のときは空の2列が解です。入力を変更せず、入力への参照も保持しません。

頂点数が `INT_MAX` を超えると `std::length_error` を送出します。通常版では`windows` の長さが異なると `std::invalid_argument`、区間が制約を外れるか辺の終点が $[0,n)$ に収まらないと `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると頂点数の上限だけを検査するので、残りの条件は呼び出し側で守ってください。

逆アッカーマン関数を $\alpha$ として、償却 $O(1+m+n\alpha(n+1))$ 時間、追加領域は $O(n+1)$ です。再帰は使いません。

[使用例](../Examples/windowed_topological_order_example.cpp) ／ [Verify](../Verify/current/submissions/windowed_topological_order.cpp)

[アルゴリズム解説](algorithms/windowed_topological_order.md)
