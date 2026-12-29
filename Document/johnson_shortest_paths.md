# Johnson 法による全点対最短路

負の重みを含む有向グラフで、複数の始点から最短距離を求めます。始点を選んで調べるときは `JohnsonShortestPaths` を構築します。全始点を順に処理するときは `for_each_johnson_distance_row` を使うと、距離行列を保存せずに各行を集計できます。

## 入力

頂点数を `n`、辺数を `m` とします。頂点番号は `0` から `n-1` までです。`JohnsonEdge{from, to, weight}` は `from` から `to` への有向辺を表します。自己ループと多重辺も使えます。重みは `std::int64_t` で、絶対値の上限は `INT64_MAX / (4 * max(1, n))` です。

## 始点を選んで距離を求める

```text
JohnsonShortestPaths(int n, std::span<const JohnsonEdge> edges)
int size() const noexcept
bool has_negative_cycle() const noexcept
std::vector<std::optional<std::int64_t>> distances(int source) const
```

構築後は入力の辺を破棄できます。`size()` は頂点数を、`has_negative_cycle()` はグラフ内に負閉路があるかどうかを返します。

`distances(source)` は始点から各頂点への最短距離を頂点番号順に返します。到達できない頂点の値は `std::nullopt` です。始点から到達できない場所も含め、グラフのどこかに負閉路があると `std::domain_error` を送出します。

```cpp
const std::vector<sirkit::JohnsonEdge> edges{{0, 1, -3}, {1, 2, 4}};
const sirkit::JohnsonShortestPaths graph(3, edges);
const auto from_zero = graph.distances(0);  // 0, -3, 1
const auto from_one = graph.distances(1);   // nullopt, 0, 4
```

## 全始点の距離を集計する

```text
template <typename Consumer>
bool for_each_johnson_distance_row(int n, std::span<const JohnsonEdge> edges, Consumer&& on_row)
```

始点番号の昇順に `on_row(source, row)` を呼び、最後に `true` を返します。`row` は `std::span<const std::optional<std::int64_t>>` で、内容は `distances(source)` と同じです。参照できるのは呼び出し中だけです。後で使う行はコピーしてください。

負閉路があるときは `on_row` を一度も呼ばずに `false` を返します。頂点数が 0 のときは何も呼ばずに `true` を返します。

## 入力の検査

頂点数が負なら `std::length_error`、端点、始点、重みが範囲外なら `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義するとこれらの検査を省きます。負閉路の判定は常に行います。

## 計算量

内部に負辺がある強連結成分 $C$ について、頂点数を $n_C$、内部の辺数を $m_C$ とします。負辺が成分間にしかなければ、構築時間は $O(1+n+m)$ です。

| 操作 | 時間 | 追加領域 |
| --- | --- | --- |
| 構築 | $O(1+n+m+\sum_C n_C m_C)$ | $O(1+n+m)$ |
| コピー構築 | $O(1+n+m)$ | $O(1+n+m)$ |
| 移動構築、`size`、`has_negative_cycle` | $O(1)$ | $O(1)$ |
| `distances` | $O(n+m\log(m+1))$ | $O(n+m)$ |
| `for_each_johnson_distance_row`（前処理を含み、受け取り側の処理を除く） | $O(1+n(n+m\log(m+1)))$ | $O(1+n+m)$ |

コピーは独立しています。移動後の元のグラフは空になります。

[使用例](../Examples/johnson_shortest_paths_example.cpp) · [行合計の Verify](https://yukicoder.me/problems/no/1344) · [負閉路と距離行列の Verify](https://onlinejudge.u-aizu.ac.jp/problems/GRL_1_C)

[アルゴリズム解説](algorithms/johnson_shortest_paths.md)
