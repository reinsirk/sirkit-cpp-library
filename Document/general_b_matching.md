# 一般グラフの最大 b-matching（Gabow 法）

頂点ごとに「選べる辺の本数」を指定し、全体でなるべく多くの無向辺を選びます。三角形のあるグラフにも使えます。[本体](../Graph/General_B_Matching.cpp)・[実行例](../Examples/general_b_matching_example.cpp)

## API

### general_b_matching

```cpp
std::vector<std::size_t> general_b_matching(
    std::span<const int> limits,
    std::span<const std::pair<int,int>> edges);
```

`limits[v]` は頂点 v に接続する辺を選べる上限です。上限まで選ぶ必要はありません。`edges[i] = {u,v}` は候補の辺を表します。返り値は選んだ **入力辺の添字** を昇順に並べたものです。解が複数ある場合はそのうち一つを返します。

**制約:** 頂点は 0 以上 `limits.size()` 未満、上限は非負、入力辺は 5,000 万本以下です。自己辺は無視します。同じ端点を結ぶ辺はそれぞれ 1 回ずつ選べます。検査時に負の上限は `invalid_argument`、不正な端点は `out_of_range`、辺数超過は検査の設定によらず `length_error` です。

**計算量:** 頂点数を n、入力辺数を m、各頂点の上限と次数の小さい方の総和を B とすると、時間は $O(n+m\sqrt{1+B})$、追加領域は $O(n+m)$ です。

## 使い方

```cpp
std::vector<int> limits{2, 1, 1};
std::vector<std::pair<int, int>> edges{{1, 2}, {0, 1}, {0, 2}};
auto ids = sirkit::general_b_matching(limits, edges); // {1, 2}
```

辺 0 を選ぶと頂点 1 と 2 の枠が埋まります。代わりに辺 1 と 2 を選ぶと、頂点 0 の枠を二つ使って合計 2 本選べます。

全上限が 1 なら通常の最大マッチングです。この場合は補助頂点を作らず、元のグラフで Gabow 法を実行します。対応相手を頂点ごとに取得したい場合は [GeneralMatching](general_matching.md) を使えます。既にそのクラスに辺を登録していれば、同じ上限を `solve_b(limits)` に渡せます。そちらの添字は自己辺を除いた `edges()` に対応します。

[アルゴリズム解説](algorithms/general_b_matching.md)
