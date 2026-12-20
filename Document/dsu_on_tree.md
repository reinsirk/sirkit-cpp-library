# DSU on Tree

各頂点について、その頂点と子孫をまとめて集計します。たとえば、木の各頂点に色が付いているとき、すべての部分木について色の種類数を求められます。

## DsuOnTree

```text
explicit DsuOnTree(std::span<const int> parents);
explicit DsuOnTree(SubtreeIntervals intervals);
```

頂点番号は0始まりで、`parents[v]` は頂点 `v` の親です。根の親は `-1` とし、根が複数ある森も扱えます。構築済みの [SubtreeIntervals](subtree_intervals.md) を渡すと、構築中はその部分木区間を共有し、構築後は走査用の順序と区間だけを保持します。頂点数を `n` として、どちらも構築は `O(n)` 時間・追加領域です。

## size

```text
int size() const noexcept;
```

頂点数を返します。計算量は `O(1)` です。

## run

```text
template <typename Add, typename Remove, typename Answer>
void run(Add &&add, Remove &&remove, Answer &&answer) const;
```

空の集計を用意し、頂点番号を受け取る関数を3つ渡します。

- `add(u)` で頂点 `u` の分を集計に足し、`remove(u)` で元に戻します。同じ頂点を途中で入れ直すことがあります。
- `answer(v)` が呼ばれた時点で、集計には `v` 自身とすべての子孫が入っています。集計はそのままにして、結果を `ans[v]` などに保存します。各頂点で1回呼ばれ、呼び出し順は決まっていません。

`run` が終わると集計は空に戻ります。3つの関数がそれぞれ `O(1)` なら、`run` は `O(n log(n + 1))` 時間、コールバック側を除く追加領域は `O(1)` です。

## 使用例

根 `0` の子は `1, 2` で、`1` の子は `3` です。赤を `0`、青を `1` とし、集計中の頂点を色ごとに数えます。

```cpp
const std::array parents{-1, 0, 0, 1};
const std::array colors{0, 0, 1, 1};
std::array<int, 2> frequency{};
std::array<int, 4> distinct{};
const sirkit::DsuOnTree tree(parents);
tree.run(
    [&](int u) { ++frequency[colors[u]]; },
    [&](int u) { --frequency[colors[u]]; },
    [&](int v) { distinct[v] = (frequency[0] != 0) + (frequency[1] != 0); });
```

`answer(1)` では頂点 `1, 3` が入っているため、赤と青が1個ずつで `distinct[1] = 2` です。全頂点の結果は番号順に `{2, 2, 1, 1}` です。

[実行できる使用例](../Examples/dsu_on_tree_example.cpp) · [指定した深さの子孫を数えるVerify](../Verify/current/submissions/dsu_on_tree_count_descendants.cpp) · [最頻値のVerify](../Verify/current/submissions/dsu_on_tree_mode.cpp)

[アルゴリズム解説](algorithms/dsu_on_tree.md)
