# 木の距離分布

距離ごとに頂点対の個数を数えます。重みのない無向木を、辺の列または隣接リストで渡します。距離は頂点間の経路に含まれる辺の本数です。`Graph` は `std::vector<std::vector<int>>` です。

```cpp
const std::vector<std::pair<int, int>> edges{{0, 1}, {1, 2}};
const auto freq = sirkit::tree_distance_frequency(3, edges);  // {0, 2, 1}

const sirkit::Graph path{{1}, {0, 2}, {1}};
const auto count = sirkit::tree_distance_frequency(path);  // {0, 2, 1}
```

## `tree_distance_frequency`

```text
std::vector<std::int64_t> tree_distance_frequency(const Graph &graph);
std::vector<std::int64_t> tree_distance_frequency(
    int n, std::span<const std::pair<int, int>> edges);
```

頂点番号は0から $n-1$ までです。辺の列では各辺を1回だけ渡します。隣接リストでは両方向に入れ、頂点数は `graph.size()` から決まります。どちらも入力を変更せず、戻った後に入力を保持しません。

`count[d]` は距離が `d` の異なる頂点の非順序対の個数です。戻り値は長さ `n` の `std::vector<std::int64_t>` で、頂点があれば `count[0]` は0です。空の入力では空の配列を返します。

例では距離1の対は $(0,1),(1,2)$ の2組、距離2は $(0,2)$ の1組です。個数は剰余を取らずに返します。

頂点数の上限は $2^{23}$ です。上限を超えると `std::length_error` を送出します。入力検査が有効なとき、負の頂点数や木の条件に反する辺には `std::invalid_argument` を送出します。長経路分解と整数畳み込みを使い、時間は $O(n\log(n+1))$、追加領域は $O(n)$ です。

`CentroidDecomposition` と `NTT` の公開 API を同梱しています。 [重心分解](centroid_decomposition.md) ／ [NTT](ntt.md)

[使用例](../Examples/tree_distance_frequency_example.cpp) ／ [Verify](../Verify/current/submissions/frequency_table_of_tree_distance.cpp)

[参考実装（toomer さんの Rust 版）](https://github.com/to-omer/competitive-library/blob/b2c7149a2523ccb3efa6605ad0c493dda7e2eaa7/crates/competitive/src/tree/distance_frequencies.rs#L6) ／ [アルゴリズム解説](algorithms/tree_distance_frequency.md)
