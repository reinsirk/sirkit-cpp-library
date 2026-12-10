# 距離行列から重み付き木を復元

全頂点間の距離から、正の重みを持つ無向木を復元します。入力で番号を付けた頂点が木の全頂点です。経路の途中に現れる頂点も、入力の距離表に含めます。

## reconstruct_tree_metric

```text
template <typename Distance>
std::optional<std::vector<TreeMetricEdge>> reconstruct_tree_metric(int n, Distance distance);
```

`distance(u, v)` は頂点 `0` から `n-1` の間の距離を、64ビット以下の整数で返します。同じ頂点の距離は0、異なる頂点間の距離は正で対称です。同じ頂点対は複数回照会できるようにします。負の `n` は `std::length_error` です。

成功すると各辺を `TreeMetricEdge{from, to, weight}` として返します。重み型は `std::uint64_t` です。頂点数が2以上なら辺数は `n-1` です。整合する0頂点または1頂点の入力は、値を持つ空の辺列になります。距離が矛盾するか、候補のパスの和が重み型に収まらない場合は `std::nullopt` です。

距離取得が $O(1)$ なら $O(n^2+1)$ 時間・$O(n+1)$ 追加領域です。渡した距離表の記憶領域は含みません。

## 使用例

表では `0` と `2` の距離が7です。復元木では `0–1` の重み2と `1–2` の重み5を足して7になります。

```cpp
const int d[3][3] = {{0, 2, 7}, {2, 0, 5}, {7, 5, 0}};
const auto tree = sirkit::reconstruct_tree_metric(3, [&](int u, int v) {
    return d[u][v];
});
assert(tree && tree->size() == 2);
```

[使用例](../Examples/tree_metric_example.cpp)・[Verify](../Verify/current/submissions/tree_metric.cpp)・[Verify問題](https://atcoder.jp/contests/abc451/tasks/abc451_e)

[アルゴリズム解説](algorithms/tree_metric.md)
