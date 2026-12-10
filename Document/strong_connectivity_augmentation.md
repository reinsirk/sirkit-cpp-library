# 有向辺を追加して強連結にする

既存の有向辺を保ったまま、どの頂点からもほかの頂点に到達できるようにします。追加する辺の最少本数と、その本数を達成する辺の組が同時に分かります。

## strong_connectivity_augmentation

```text
std::vector<std::pair<int, int>> strong_connectivity_augmentation(
    int n, std::span<const std::pair<int, int>> edges);
```

辺の組は入力・出力ともに `{from, to}` の順です。頂点は `0` から `n-1` で、入力には自己ループ、多重辺、孤立頂点を含められます。負の頂点数は `std::length_error`、範囲外の端点は `std::out_of_range` です。

返された辺をすべて元のグラフに追加します。各辺は元の頂点番号を使い、入力に存在しません。空グラフと、すでに強連結なグラフでは空列になります。構成は複数あり得ます。

強連結成分が2つ以上あるとき、最少本数は、縮約したグラフで入辺がない成分数と出辺がない成分数の大きい方です。孤立した成分は両方に数えます。頂点数を $n$、辺数を $m$ とすると $O(n+m+1)$ 時間・領域です。

## 使用例

```cpp
const std::array edges{std::pair{0, 1}, std::pair{1, 2}};
const auto added = sirkit::strong_connectivity_augmentation(3, edges);
assert((added == std::vector{std::pair{2, 0}}));
```

`2 → 0` を追加すると3頂点を一周できるため、どの頂点から出発しても残りの頂点に到達できます。

[使用例](../Examples/strong_connectivity_augmentation_example.cpp)・[Verify](../Verify/current/submissions/strong_connectivity_augmentation.cpp)・[Verify問題](https://onlinejudge.u-aizu.ac.jp/problems/0366)

[アルゴリズム解説](algorithms/strong_connectivity_augmentation.md)
