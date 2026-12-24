# 圧縮木（Virtual Tree）

指定した頂点とその最近共通祖先（LCA）だけを残し、頂点間の距離を保ったまま木を縮めます。色ごとに頂点間の距離の和を求めるときなどに、同じ木で指定頂点を変えて繰り返し使えます。[本体](../Graph/Virtual_Tree.cpp)

## `VirtualTree`

```text
VirtualTree(int n, std::span<const std::pair<int, int>> edges, int root = 0);
```

頂点番号が $0$ から $n-1$ の無向木を、`root` を根として前処理します。辺は端点の組で渡します。入力への参照は保持しません。空の木を作るときは $n=0$ とし、辺を空にして既定の根 `0` を使います。

$n$ が負なら `std::length_error` を投げます。通常版では、根や端点が範囲外の場合や、与えた辺が木をなさない場合に `std::invalid_argument` を投げます。時間と領域はともに $O(n)$ です。

## `build`

```text
std::vector<VirtualTree::Node> build(std::span<const int> terminals) const;
```

`terminals` に含まれる頂点と、各頂点対の LCA から圧縮木を作ります。入力の順序は自由で、重複はまとめます。指定が空なら結果も空です。通常版では頂点が範囲外なら `std::out_of_range` を投げます。

結果が空でなければ、指定頂点すべての LCA が先頭に来ます。この頂点が圧縮木の根です。

- `int vertex` は元の頂点番号です。
- `int parent` は圧縮木の親を表す要素の添字です。親は子より前に並び、根の `parent` は `-1` です。
- `int distance` は元の木で親までの道に含まれる辺の本数です。根では `0` です。
- `bool terminal` は `vertex` が `terminals` に含まれるときだけ `true` です。

重複を含む指定数を $k$ とすると、固定長の整数を使うこの実装では、時間と追加領域はともに $O(k+1)$ です。異なる指定頂点が $d$ 個あり、$d>0$ なら、圧縮木の頂点数は高々 $2d-1$ です。

## 使用例

```cpp
const std::array edges{std::pair{0, 1}, std::pair{1, 2}, std::pair{1, 3}, std::pair{3, 4}};
const sirkit::VirtualTree tree(5, edges);
const std::array terminals{4, 2, 4};
const auto nodes = tree.build(terminals);  // 根は頂点1。子は頂点2と4。
assert(nodes[1].distance + nodes[2].distance == 3);
```

[使用例](../Examples/virtual_tree_example.cpp)・[距離積のVerify](../Verify/current/submissions/virtual_tree_distance_product.cpp)・[同色の距離和のVerify](../Verify/current/submissions/virtual_tree_color_distance.cpp)

[アルゴリズム解説](algorithms/virtual_tree.md)
