# 次数上限付きで木の辺を選ぶ

木の各頂点で、選んだ辺の本数が指定した上限を超えないようにしながら、辺の重みの総和を最大にします。上限をすべて1にすると、木の最大重みマッチングが求まります。

```cpp
const std::array cap{1, 1, 1};
const std::array edges{sirkit::TreeBMatchingEdge{0, 1, 4},
                       sirkit::TreeBMatchingEdge{1, 2, 7}};
const auto best = sirkit::maximum_weight_tree_b_matching(cap, edges);
// 頂点1で両方の辺を選ぶことはできない。重み7の辺だけを選ぶ。
// best.weight == 7、best.edge_ids == {1}。
```

## `maximum_weight_tree_b_matching`

```text
TreeBMatchingResult maximum_weight_tree_b_matching(
    std::span<const int> max_degree, std::span<const TreeBMatchingEdge> edges);
```

- `max_degree[v]` は頂点 `v` で選べる辺の本数です。0なら、その頂点に接する辺をすべて見送ります。
- `edges[i]` には `TreeBMatchingEdge{from, to, weight}` として無向辺の両端と重みを渡します。頂点番号と辺番号は0始まりです。
- 戻り値の `weight` は最大の総和、`edge_ids` は選んだ辺の入力添字の列です。複数の最適解があれば1つを返します。列挙順は決まっていません。

辺を1本も選ばなくても構いません。空木や1頂点の木、重みがすべて負の木では、総和は0で辺の列は空です。

**制約**

`max_degree` の長さを $n$ とします。上限は非負です。各頂点の番号は `int` に収め、空木を除いて $n-1$ 本の辺で木を作ってください。各辺の重みは `std::int64_t` で、最適な総和がこの型の上限を超えると `std::overflow_error` を送出します。

**計算量**

固定幅の整数を使い、最悪でも $O(n+1)$ 時間・領域です。深い木でも再帰せずに処理します。

[使用例](../Examples/tree_b_matching_example.cpp) ／ [Verify](../Verify/current/submissions/tree_b_matching.cpp)

[アルゴリズム解説](algorithms/tree_b_matching.md)
