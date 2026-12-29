# 辺追加と最小全域森

重み付き無向辺を1本ずつ追加し、その時点の最小全域森を保ちます。辺の追加順を先に決める必要はありません。

```cpp
sirkit::IncrementalMinimumSpanningForest forest(3);
forest.add_edge(0, 1, 5);
forest.add_edge(1, 2, 8);
const auto update = forest.add_edge(0, 2, 1);
// update.edge_id == 2, update.selected == true, update.removed_edge == 1
// forest.total_weight() == 6
```

## `IncrementalMinimumSpanningForest`

```text
explicit IncrementalMinimumSpanningForest(int n);
```

辺のない $n$ 頂点の無向グラフを作ります。頂点番号は0から $n-1$ です。$n$ は非負で、$2n-1$ が `int` に収まる必要があります。32ビットの `int` なら $n \le 2^{30}$ です。この範囲を外れると `std::length_error` を送出します。初期化には $O(n+1)$ 時間・領域を使います。

## `add_edge`

```text
IncrementalMsfInsertion add_edge(int from, int to, std::int64_t weight);
```

`from` と `to` を結ぶ辺を1本追加します。重みには負の値も使えます。自己ループは採用せず、多重辺は個別に扱います。採用中の辺と同じ重みの新辺を入れ替えることはありません。追加は償却 $O(\log(n+1))$ 時間です。

戻り値には次の情報が入ります。

| メンバー | 意味 |
| --- | --- |
| `edge_id` | 今回追加した辺の番号。採否を問わず、入力順に0から付けます。 |
| `selected` | 新しい辺を採用したかどうか。 |
| `removed_edge` | 交換で外した辺の入力番号。外した辺がなければ `std::nullopt`。 |

新辺と両端の間の経路が作る閉路で、最も重い辺が複数あるときは、そのうちの1本を交換の候補にします。`removed_edge` で外れた番号を消し、`selected` が真のときに `edge_id` を加えると、現在の森の辺集合を手元でも管理できます。

通常版は頂点番号が範囲外なら `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を指定した場合は頂点番号の検査を省きます。追加件数を `std::size_t` で表せなくなる場合は、どちらの版でも `std::overflow_error` を送出します。

## `total_weight`

```text
std::int64_t total_weight() const;
```

森の重み合計を $O(1)$ で返します。`std::int64_t` の範囲外なら `std::overflow_error` を送出し、その後も辺を追加できます。

## `size`

```text
int size() const noexcept;
```

頂点数を $O(1)$ で返します。

## `edge_count`

```text
std::size_t edge_count() const noexcept;
```

不採用の辺も含む追加件数を $O(1)$ で返します。

## `component_count`

```text
int component_count() const noexcept;
```

現在の連結成分数を $O(1)$ で返します。

`LinkCutTree` の公開 API を同梱しています。 [Link-Cut Tree](link_cut_tree.md)

[使用例](../Examples/incremental_minimum_spanning_forest_example.cpp) ／ [Verify](../Verify/current/submissions/incremental_minimum_spanning_forest.cpp)

[アルゴリズム解説](algorithms/incremental_minimum_spanning_forest.md)
