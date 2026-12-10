# 線形時間前処理の最小共通祖先

根付き木で、2頂点の共通祖先のうち最も深い頂点を求めます。入力は頂点の親を並べた配列です。親が変わらない森を一度構築し、祖先や距離を繰り返し照会できます。

## 構築

```text
explicit LinearLCA(std::span<const int> parents);
```

頂点番号は0始まりで、`parents[v]` に頂点 `v` の親を設定します。各木の根では `-1` を設定します。親と子の番号の大小関係は自由です。空の森も構築できます。

頂点数 $n$ が `(INT_MAX - 1) / 2` を超えると `std::length_error` です。親が `-1` または範囲内の頂点でなければ `std::out_of_range`、親をたどって閉路ができるなら `std::invalid_argument` です。構築に $O(n+1)$ 時間・領域を使います。

## 最小共通祖先

```text
int get(int u, int v) const;
int operator()(int u, int v) const;
```

どちらの呼び方でも同じ祖先を返します。2頂点が異なる木に属する場合は `-1`、同じ頂点を2回渡すとその頂点です。照会は有効な頂点番号を渡し、1回 $O(1)$ です。

## 深さと距離

```text
int depth_of(int vertex) const;
int get_distance(int u, int v) const;
```

`depth_of` は所属する木の根からの辺数で、根では0です。`get_distance` は2頂点のパスの辺数で、別の木に属する頂点対では `-1` です。照会は有効な頂点番号を渡し、どちらも $O(1)$ です。

## 頂点数

```text
int size() const noexcept;
```

頂点数を $O(1)$ で返します。

## 使用例

```cpp
const std::array parents{-1, 0, 0, 1, -1};
const sirkit::LinearLCA lca(parents);
assert(lca.get(2, 3) == 0);
assert(lca(1, 3) == 1);                  // 1 は 3 の祖先
assert(lca.get_distance(2, 3) == 3);     // 2 → 0 → 1 → 3
assert(lca.get(0, 4) == -1);              // 4 は別の木の根
```

[使用例](../Examples/linear_lca_example.cpp)・[Verify](../Verify/current/submissions/linear_lca.cpp)・[AtCoder Algorithm Lectures](https://info.atcoder.jp/entry/algorithm_lectures/linear_time_lca)

[アルゴリズム解説](algorithms/linear_lca.md)
