# 巡回順から二分木を復元

訪問順が異なる2つの頂点列から、二分木の根と左右の子を復元します。通りがけ順は左の部分木・根・右の部分木の順です。行きがけ順では根を先に、帰りがけ順では根を最後に訪れます。

## 行きがけ順または帰りがけ順から復元

```text
std::optional<IndexedBinaryTree> binary_tree_from_preorder_inorder(
    std::span<const int> preorder, std::span<const int> inorder);
std::optional<IndexedBinaryTree> binary_tree_from_postorder_inorder(
    std::span<const int> postorder, std::span<const int> inorder);
```

両方の列に、0から `n-1` までの頂点番号が1回ずつ現れる必要があります。同じ木の訪問順であれば `IndexedBinaryTree` を、並びが矛盾するか順列の条件を満たさなければ `std::nullopt` を返します。

`root` は根の番号です。`children[v][0]` が左の子、`children[v][1]` が右の子で、該当する子がいなければ `-1` です。2つの列が空なら根が `-1` で子の列も空の木を返します。どちらの復元も $O(n+1)$ 時間・領域です。

## 使用例

```cpp
const std::array preorder{0, 1, 3, 2};
const std::array inorder{3, 1, 0, 2};
const auto tree = sirkit::binary_tree_from_preorder_inorder(preorder, inorder);
assert(tree && tree->root == 0);
assert((tree->children[0] == std::array{1, 2}));
assert((tree->children[1] == std::array{3, -1}));
```

[使用例](../Examples/binary_tree_traversal_example.cpp)・[Verify](../Verify/current/submissions/binary_tree_traversal.cpp)

[アルゴリズム解説](algorithms/binary_tree_traversal.md)
