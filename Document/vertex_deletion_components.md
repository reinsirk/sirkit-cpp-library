# 各頂点を削除した場合の連結成分数

元の無向グラフから頂点を一つだけ削除した場合を、全頂点についてまとめて計算します。削除した頂点につながる辺も取り除きます。

## vertex_deletion_components

```text
VertexDeletionComponentsResult vertex_deletion_components(
    int n, std::span<const std::pair<int, int>> edges);
```

頂点番号は0始まりで、各無向辺は端点の組にします。自己ループ、多重辺、孤立頂点も扱えます。負の頂点数は `std::length_error`、範囲外の端点は `std::out_of_range` です。

- `original_count` は削除前の連結成分数です。
- `after_deleting[v]` は `v` だけを削除したときのグラフ全体の連結成分数です。
- `separated_pairs[v]` は、削除前に連結だった2頂点がその削除で分かれる個数です。順序を区別せず、削除した頂点自身は数えません。

空グラフでは成分数0、結果の2つの配列は空です。頂点数 $n$、辺数 $m$ に対して $O(n+m+1)$ 時間・領域です。

## 使用例

```cpp
const std::array edges{std::pair{0, 1}, std::pair{1, 2}};
const auto result = sirkit::vertex_deletion_components(4, edges);
assert(result.original_count == 2);
assert(result.after_deleting[1] == 3 && result.separated_pairs[1] == 1);
assert(result.after_deleting[3] == 1 && result.separated_pairs[3] == 0);
```

頂点1を削除すると頂点0と2だけが新たに分かれます。孤立頂点3を削除すると成分が一つ減ります。

[使用例](../Examples/vertex_deletion_components_example.cpp)・[Verify](../Verify/current/submissions/vertex_deletion_components.cpp)

[アルゴリズム解説](algorithms/vertex_deletion_components.md)
