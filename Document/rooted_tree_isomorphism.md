# 根付き部分木の同型判定

各頂点を根とする部分木に番号を振ります。子の並び順を変えて一致する木には同じ番号が付きます。

```cpp
// 0 の子は 1, 2, 3。4 の子は 5, 6, 7。1 と 7 はそれぞれ葉を一つ持つ。
std::vector<int> parent{-1, 0, 0, 0, -1, 4, 4, 4, 1, 7};
auto result = sirkit::rooted_subtree_classes(parent);
// result.count == 3（葉、葉を1つ持つ木、根を含む5頂点の木）
// result.class_id[0] == result.class_id[4]
// result.class_id[1] == result.class_id[7]
```

## `rooted_subtree_classes`

```text
RootedSubtreeClasses rooted_subtree_classes(std::span<const int> parent);
```

- `parent[v]` に頂点 $v$ の親の番号を入れます。頂点番号は0始まりで、親の番号が子の番号より大きくても構いません。根には `-1` を指定します。
- 戻り値の `count` は部分木の種類数、`class_id[v]` は頂点 $v$ の分類番号です。番号は `[0, count)` の整数で、同じ呼び出しの中でだけ比較できます。
- 複数の木を比べるには、例のように頂点番号をずらして一つの森にしてください。空の森では `count` は0、`class_id` は空です。

頂点数が `int` の上限を超えると `std::length_error` を送出します。検査有効時は親番号の範囲外で `std::out_of_range`、親をたどって閉路ができる場合は `std::invalid_argument` を送出します。

頂点数を $n$ とすると、時間も領域も $O(n)$ です。

[使用例](../Examples/rooted_tree_isomorphism_example.cpp) ／ [Verify](../Verify/current/submissions/rooted_tree_isomorphism_classification.cpp)

[アルゴリズム解説](algorithms/rooted_tree_isomorphism.md)
