# 最小費用全域木パッキング

無向グラフで、辺を共有しない全域木を `k` 本作ります。選んだ辺の費用の合計を最小にします。

```cpp
const std::vector<sirkit::SpanningTreePackingEdge> edges{
    {0, 1, 1}, {0, 2, 1}, {0, 3, 1}, {1, 2, 2}, {2, 3, 2}, {3, 1, 2}, {1, 3, 5}};
const auto pack = sirkit::minimum_cost_spanning_tree_packing(4, edges, 2);
if (pack) {
    std::cout << pack->cost << '\n';             // 9
    std::cout << pack->trees[0].size() << '\n';  // 3
}
```

## `minimum_cost_spanning_tree_packing`

```text
std::optional<SpanningTreePacking> minimum_cost_spanning_tree_packing(
    int n, std::span<const SpanningTreePackingEdge> edges, int k);
```

- `n` は頂点数、`k` は必要な全域木の本数です。どちらも非負です。
- `edges` には無向辺 `SpanningTreePackingEdge{from, to, weight}` を並べます。両端は `[0,n)` の頂点番号です。費用は `std::int64_t` で、負の値も使えます。多重辺は別々に使えます。自己ループは無視します。

`k` 本を作れなければ `std::nullopt` を返します。作れる場合は `SpanningTreePacking` に次の二つの値を格納して返します。

- `cost` は総費用の最小値です。`std::int64_t` に収まらないときは `std::overflow_error` を送出します。
- `trees` は `std::vector<std::vector<std::size_t>>` です。`trees[i]` に `i` 番目の木の辺番号を並べます。辺番号は `edges` の0始まりの添字です。

`k=0` なら費用0で木の列は空です。`k>0` で頂点がなければ作れません。頂点が1個なら、各木の辺番号列は空で費用は0です。

辺数を $m$ として、最悪 $O(1+m\log(m+1)+(kn)^2)$ 時間、$O(1+m+kn)$ 領域です。非連結でも成分ごとに1本の木を求めたい場合は、[最小全域森](minimum_spanning_tree.md)を使えます。

[使用例](../Examples/minimum_cost_spanning_tree_packing_example.cpp) ／ [参照テスト](../Verify/current/tests/minimum_cost_spanning_tree_packing_reference_test.cpp)

[アルゴリズム解説](algorithms/minimum_cost_spanning_tree_packing.md)
