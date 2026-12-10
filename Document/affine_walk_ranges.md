# 反転と平行移動を伴う有向グラフの歩道

始点で座標0から出発し、辺を通るたびに座標を変換します。各頂点に着くときに取り得る座標の範囲を求めます。

## affine_walk_ranges

```text
std::vector<WalkWeightRange> affine_walk_ranges(
    int n, std::span<const AffineWalkEdge> edges, int source);
```

辺は `AffineWalkEdge{from, to, reflect, shift}` です。`reflect` が真なら座標を `-x + shift`、偽なら `x + shift` に変えます。頂点番号は0始まりで、同じ頂点や辺を何度通っても構いません。始点では辺を通らない座標0も候補です。

頂点数は1以上 `INT_MAX / 2` 以下、`shift` の絶対値は `INT32_MAX` 以下です。頂点数を外れると `std::length_error`、無効な端点・始点・シフトは `std::out_of_range` です。

答えは頂点順です。`reachable` は到達できるか、`unbounded` は座標が上または下へいくらでも伸びるかを示します。到達できて有界な場合に `minimum` と `maximum` が実際の最小・最大です。到達できない場合や無限に伸びる場合は、両方の値が0になります。有界な場合もその間の整数すべてを取れるとは限りません。

頂点数を $n$、辺数を $m$ とすると $O(n+m)$ 時間・領域です。

## 使用例

```cpp
const std::array edges{
    sirkit::AffineWalkEdge{0, 1, false, 3},
    sirkit::AffineWalkEdge{0, 1, false, 7},
    sirkit::AffineWalkEdge{1, 2, true, 10},
};
const auto ranges = sirkit::affine_walk_ranges(4, edges, 0);
assert(ranges[2].reachable && !ranges[2].unbounded);
assert(ranges[2].minimum == 3 && ranges[2].maximum == 7);
assert(!ranges[3].reachable);
```

頂点1では座標3と7のどちらかになり、反転して10を足すと頂点2では7と3になります。

[使用例](../Examples/affine_walk_ranges_example.cpp)・[Verify](../Verify/current/submissions/affine_walk_ranges.cpp)

[アルゴリズム解説](algorithms/affine_walk_ranges.md)
