# 隣接頂点の差が1になる整数割り当て

無向森の頂点に整数を割り当てます。値は頂点ごとの許容範囲に収まり、辺の両端の差の絶対値が1になる必要があります。

## unit_step_forest_labels

```text
std::optional<std::vector<std::int64_t>> unit_step_forest_labels(
    int n, std::span<const std::pair<int, int>> edges,
    std::span<const IntegerLabelInterval> allowed);
```

頂点番号は0始まりで、各無向辺は端点の組を1つ渡します。`allowed[v]` は `IntegerLabelInterval{lower, upper}` で表す閉区間です。値を `x` に固定するには `{x, x}`、制約がない頂点には `{}` を使います。`allowed` には各頂点の区間を1つずつ入れます。

解があれば頂点順のラベル列を返し、解がなければ `std::nullopt` です。空の森には値を持つ空列を返します。負の頂点数は `std::length_error` です。入力検査が有効な場合、端点が範囲外なら `std::out_of_range`、区間数が頂点数と異なるか辺が森をなさなければ `std::invalid_argument` です。時間・領域ともに $O(n+1)$ です。

## 使用例

```cpp
const std::array edges{std::pair{0, 1}, std::pair{1, 2}};
const std::array<sirkit::IntegerLabelInterval, 3> allowed{{{4, 4}, {}, {6, 6}}};
const auto labels = sirkit::unit_step_forest_labels(3, edges, allowed);
assert((labels && *labels == std::vector<std::int64_t>{4, 5, 6}));
```

この例では中央の値は5に決まります。頂点2を5に固定すると、2本の辺を通って4から奇数へ変えることはできないので解がありません。

[使用例](../Examples/unit_step_forest_labels_example.cpp)・[Verify](../Verify/current/submissions/unit_step_forest_labels.cpp)

[アルゴリズム解説](algorithms/unit_step_forest_labels.md)
