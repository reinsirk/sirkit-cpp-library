# 永続 Li Chao 木

直線や線分を追加し、指定した $x$ 座標での最小値を求めます。過去の版を残したまま、どの版からでも更新できます。

```cpp
sirkit::PersistentLiChaoTree tree({0, 1, 3});
const auto a = tree.add_line({}, {2, 5});
const auto b = tree.add_segment(a, 0, 3, {0, 2});
const auto before = tree.get(a, 1); // 7
const auto inside = tree.get(b, 1); // 2
const auto outside = tree.get(b, 3); // 11
```

[実行できる使用例](../Examples/persistent_li_chao_example.cpp)・[実装](../DataStructure/Persistent_Li_Chao_Tree.cpp)

## `PersistentLiChaoTree`

```text
template<std::signed_integral T = std::int64_t>
explicit PersistentLiChaoTree(std::vector<T> coordinates)
```

照会に使う座標をすべて渡します。入力の個数を $m$、重複を除いた個数を $n$ とします。
8、16、32、64ビットの整数なら構築に $O(m+1)$ 時間、それ以外は $O(1+m\log(m+1))$ 時間かかります。どちらも $O(m+1)$ の領域を使います。

- `PersistentLiChaoTree<T>::Line{slope, intercept}` は直線 $y = \mathrm{slope}\cdot x + \mathrm{intercept}$ です。評価する座標では、積も和も `T` に収まるようにしてください。
- `PersistentLiChaoTree<T>::Version{}` は空の版です。更新後の版は、その版を作った木で使います。
- 木をコピーすると、それまでの版を両方の木で使えます。コピー後の更新は互いに独立です。別の木を代入した後は、代入前の版をそのまま渡さないでください。

以下では $H=1+\lceil\log_2(\max(1,n))\rceil$ とします。

## `add_line`

```text
PersistentLiChaoTree<T>::Version add_line(
    PersistentLiChaoTree<T>::Version version, PersistentLiChaoTree<T>::Line line)
```

`version` に全登録座標で有効な直線を追加し、更新後の版を返します。償却 $O(H)$ 時間と $O(H)$ の追加領域を使います。

## `add_segment`

```text
PersistentLiChaoTree<T>::Version add_segment(
    PersistentLiChaoTree<T>::Version version, T left, T right,
    PersistentLiChaoTree<T>::Line line)
```

半開区間 `[left, right)` でのみ有効な直線を加え、更新後の版を返します。
`left <= right` が必要です。区間の端点は未登録でも構いません。償却 $O(H^2)$ 時間と $O(H^2)$ の追加領域を使います。

## `get`

```text
std::optional<T> get(PersistentLiChaoTree<T>::Version version, T x) const
```

指定した版で、座標 `x` における最小値を $O(H)$ 時間で返します。未登録の座標や有効な直線がない座標では `std::nullopt` を返します。

## `node_count`

```text
std::size_t node_count() const
```

木が保持している節点の総数を $O(1)$ 時間で返します。複数の版で共有する節点は1回だけ数え、未使用の領域は含めません。

## `snapshot`

```text
std::pair<PersistentLiChaoTree<T>, PersistentLiChaoTree<T>::Version>
snapshot(PersistentLiChaoTree<T>::Version version) const
```

指定した版だけを独立した木に写し、新しい木とその版を組で返します。
元の木と各版はそのまま使えます。時間と追加領域はともに $O(n+1)$ です。

```cpp
auto [copy, v] = tree.snapshot(b);
const auto latest = copy.get(v, 1); // 2
const auto previous = tree.get(a, 1); // 7
```

過去の版が不要になったら、`std::tie(tree, current) = tree.snapshot(current);` で現在の版だけを残せます。この例では `<tuple>` をインクルードし、`current` には代入できる変数を使います。元の木が確保した領域のうち、ほかの木と共有している部分は、最後の参照がなくなるまで残ります。

[アルゴリズム解説](algorithms/persistent_li_chao_tree.md)
