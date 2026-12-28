# 有向グラフの郵便配達問題

[Directed_Postman_Route.cpp](../Graph/Directed_Postman_Route.cpp) は、指定した頂点から全ての有向辺を少なくとも1回通る歩道のうち、費用の合計が最小になるものを求めます。費用や各辺の通過回数だけ必要なら、長い歩道を展開せずに済みます。

```cpp
const std::vector<sirkit::DirectedPostmanEdge> edges{{0, 1, 3}, {0, 1, 5}, {1, 0, 2}};
const auto plan = sirkit::minimum_directed_postman_plan(2, edges);        // 費用10、終点1
const auto route = sirkit::minimum_directed_postman_route(2, edges, 0, 0); // 費用12、始点に戻る
```

## 辺の指定と通過回数

```text
struct DirectedPostmanEdge { int from, to; std::int64_t weight; };
struct DirectedPostmanPlan { std::int64_t cost; int finish; std::vector<int> traversals; };

std::optional<DirectedPostmanPlan> minimum_directed_postman_plan(
    int n, std::span<const DirectedPostmanEdge> edges, int start = 0, int finish = -1);
```

頂点は0から `n-1`、重みは非負です。自己辺や同じ向きの多重辺も別々に数えます。`finish` を省略するか `-1` にすると終点を自由に選びます。`start` と同じ頂点を指定すると、最後に始点へ戻ります。

`cost` は最小費用、`finish` は実際の終点です。`traversals[i]` は `edges[i]` を通る回数です。解が複数あればそのうちの一つを返し、全辺を通れなければ `std::nullopt` を返します。辺がなければ始点で終わる歩道だけがあります。

## 歩道の復元

```text
struct DirectedPostmanRoute { std::int64_t cost; std::vector<int> vertices, edge_ids; };

std::optional<DirectedPostmanRoute> minimum_directed_postman_route(
    int n, std::span<const DirectedPostmanEdge> edges, int start = 0, int finish = -1);
```

引数と失敗時の戻り値は通過回数を求める関数と同じです。`vertices[i]` から `vertices[i+1]` へは `edges[edge_ids[i]]` を使います。どちらの関数も入力を変更せず、結果は入力から独立しています。

## 計算量と制約

頂点数を $n$、入力の辺数を $m$、最小費用流の増流回数を $A$ とすると、時間は $O((A+1)(n+m)\log(n+m+1))$、領域は $O(n+m)$ です。追加で通る経路の始点か終点が一つに決まる場合は、1回の最短路探索で処理でき、時間は $O((n+m)\log(n+m+1))$ です。

歩道の復元には、辺の通過回数の合計に比例する時間と領域も使います。通過回数が大きくなる例は、長さ $k$ の片道と、その終点から始点へ戻る $k$ 本の平行辺です。始点に戻る歩道では片道を $k$ 回通るため、$2k$ 本の辺に対し $k^2+k$ 回の通過が必要です。費用だけ必要なら `minimum_directed_postman_plan` を使ってください。

- 頂点がなければ `std::invalid_argument`、頂点数か辺数が `INT_MAX-2` を超えれば `std::length_error` を送出します。復元する配列が長すぎる場合も `std::length_error` です。
- 通常版では範囲外の頂点に `std::out_of_range`、負の重みに `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` でこの二つの検査を省きます。
- 辺の重みの合計、[最小費用流](min_cost_flow.md)の途中計算、総費用が `std::int64_t` に収まらなければ `std::overflow_error` を送出します。歩道が存在しないと判明する前にこの例外が起きる場合もあります。

[使用例](../Examples/directed_postman_route_example.cpp) ／ [Verify](../Verify/current/submissions/directed_postman_route.cpp) ／ [無向グラフの郵便配達](chinese_postman_route.md)

[アルゴリズム解説](algorithms/directed_postman_route.md)
