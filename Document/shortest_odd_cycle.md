# 最短の奇数長閉路

無向グラフで辺数が奇数の単純閉路を探し、そのうち最短の1つを返します。奇数長閉路がなければグラフは二部グラフです。

## shortest_odd_cycle

```text
std::vector<int> shortest_odd_cycle(int n,
                                   std::span<const std::pair<int, int>> edges);
```

頂点は `0` から `n-1` です。各無向辺は端点を1組だけ渡します。自己ループと多重辺も扱えます。負の `n` は `std::length_error`、範囲外の端点は入力検査が有効なときに `std::out_of_range` です。

戻り値は閉路を一周する順の頂点列です。最後の頂点と最初の頂点も辺でつながっています。最初の頂点は末尾に重ねないので、列の長さが閉路の辺数です。同じ長さの候補が複数ある場合はそのうち1つを返します。自己ループがあれば長さ1、奇数長閉路がなければ空列です。

頂点数を $n$、辺数を $m$ とすると最悪 $O(n(n+m)+1)$ 時間・$O(n+m+1)$ 領域です。二部グラフの連結成分では各頂点からの探索を省きます。

## 使用例

```cpp
const std::array edges{std::pair{0, 1}, std::pair{1, 2},
                       std::pair{2, 0}, std::pair{2, 3}};
const auto cycle = sirkit::shortest_odd_cycle(4, edges);
assert(cycle.size() == 3);  // 頂点 0, 1, 2 の三角形
```

[使用例](../Examples/shortest_odd_cycle_example.cpp)・[Verify](../Verify/current/submissions/shortest_odd_cycle.cpp)・[Verify問題](https://yukicoder.me/problems/no/3291)

[アルゴリズム解説](algorithms/shortest_odd_cycle.md)
