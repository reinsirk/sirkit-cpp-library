# 削除できるオフライン Li Chao 木

関数の追加、削除、最小値の照会を順に登録します。最後に `solve()` を呼ぶと、各照会の時点で有効だった関数の最小値がまとめて得られます。

```cpp
sirkit::OfflineLiChaoTree<int> lines;
const auto id = lines.add_line({2, 1});
lines.add_segment(0, 2, {0, 4});
lines.query(1);
lines.erase(id);
lines.query(1);
const auto answer = lines.solve();  // 3, 4
```

[実行できる使用例](../Examples/offline_li_chao_tree_example.cpp)・[実装](../DataStructure/Offline_Li_Chao_Tree.cpp)・[AtCoderでの使用例](../Verify/current/submissions/offline_li_chao_tree_coins.cpp)

## `OfflineLiChaoTree`

```text
template<class X, class Function = OfflineLiChaoLine<X>>
OfflineLiChaoTree()
```

空の履歴を $O(1)$ 時間で作ります。

- `X` はコピー可能で、全順序を持つ座標の型です。
- 既定の `OfflineLiChaoLine<X>{a, b}` は $ax+b$ を表します。整数で計算する場合は、積と和がどちらも型の範囲に収まるようにしてください。
- 自作の `Function` は `const` で呼び出せるようにします。戻り値はムーブ構築と `<` による比較ができる型にしてください。関数がコピーできない場合は、関数と座標のムーブ構築が `noexcept` である必要があります。
- どの2関数についても、両方が有効な座標を昇順に見たとき、大小比較の真偽が変わるのは高々1回とします。

以下の `Tree` は `OfflineLiChaoTree<X, Function>` を指します。`Tree::id_type` は `std::size_t`、`Tree::value_type` は関数の戻り値から参照と `const`、`volatile` を除いた型です。関数の評価や値の比較、コピー、ムーブは $O(1)$ 時間とします。

## `add_line`

```text
Tree::id_type add_line(Function function)
```

すべての座標で有効な関数を登録し、削除に使うIDを返します。償却 $O(1)$ 時間です。

## `add_segment`

```text
Tree::id_type add_segment(X left, X right, Function function)
```

半開区間 `[left, right)` でのみ有効な関数を登録し、IDを返します。`left <= right` が必要です。償却 $O(1)$ 時間です。

## `erase`

```text
void erase(Tree::id_type id)
```

登録した関数を $O(1)$ 時間で削除します。同じ履歴で発行された、まだ削除していないIDを渡します。登録済みの照会の答えは変わりません。

## `query`

```text
std::size_t query(X x)
```

座標 `x` での照会を登録し、`solve()` の戻り値における0始まりの添字を返します。償却 $O(1)$ 時間です。

## `solve`

```text
std::vector<std::optional<Tree::value_type>> solve() const
```

各照会の最小値を登録順に返します。候補がない場合は `std::nullopt` です。履歴は残るので、操作を追加してからもう一度呼び出せます。

照会数を $Q$、異なる照会座標の数を $X$、全域と区間への追加回数をそれぞれ $A,S$ とします。
$H=\log(X+2)$、$L=\log(Q+2)$ とおくと、時間は $O(1+QL+L(AH+SH^2))$、追加領域は $O(1+Q+(A+S)L+AH+SH^2)$ です。

[アルゴリズム解説](algorithms/offline_li_chao_tree.md)
