# 木の上を歩く向きの最適化

木の上を何回か歩くとき、それぞれの出発点と到着点を入れ替えられます。各辺について使った向きの数を0・1・2と数え、この合計が最大になるよう向きを決めます。

## orient_tree_walks

```text
TreeWalkOrientationResult orient_tree_walks(
    int n, std::span<const std::pair<int, int>> edges,
    std::span<const std::pair<int, int>> walks);
```

`edges` には0始まりの無向木の辺を1本ずつ、`walks` には各移動の出発点と到着点を渡します。同じパスを複数回渡すと、それぞれの向きを独立に選べます。両端が同じパスは辺を使いません。空の木には空の辺列とパス列を渡します。頂点数は `(INT_MAX - 1) / 2` 以下です。

`covered_directions` は最大値、`reversed` は入力順の `std::vector<bool>` です。`reversed[i]` が真なら `walks[i]` の到着点から出発点へ、偽なら入力どおりに歩きます。頂点数を $n$、パス数を $m$ とすると $O(n+m+1)$ 時間・領域です。

## 使用例

```cpp
const std::array edges{std::pair{0, 1}, std::pair{1, 2}};
const std::array walks{std::pair{0, 2}, std::pair{0, 2}};
const auto result = sirkit::orient_tree_walks(3, edges, walks);
assert(result.covered_directions == 4);
assert(result.reversed[0] != result.reversed[1]);
```

同じ道を一度ずつ反対向きに歩くので、2本の辺それぞれを両方向に使えます。

[使用例](../Examples/tree_walk_orientation_example.cpp)・[Verify](../Verify/current/submissions/tree_walk_orientation.cpp)

[アルゴリズム解説](algorithms/tree_walk_orientation.md)
