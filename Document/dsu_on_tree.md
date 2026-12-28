# DSU on Tree

[DsuOnTree](../Graph/DSU_On_Tree.cpp) は各頂点について、その頂点と子孫をまとめて集計します。色ごとの個数のように頂点を1つずつ取り除ける集計には `run`、最大値のように集計全体を空にする方が簡単な場合には `run_with_reset` が使えます。

## DsuOnTree

```text
explicit DsuOnTree(std::span<const int> parents);
explicit DsuOnTree(SubtreeIntervals intervals);
```

頂点数を `n` とし、頂点番号は `0` から `n - 1` までとします。`parents[v]` は頂点 `v` の親で、根の親は `-1` です。親と子の番号の大小に制約はありません。空の森も、根が複数ある森も扱えます。

頂点数が `int` の最大値を超えると `std::length_error`、親が `-1` でも有効な頂点番号でもないと `std::out_of_range`、閉路があると `std::invalid_argument` を送出します。

構築済みの [SubtreeIntervals](subtree_intervals.md) を渡すと、構築中はその部分木区間を共有します。どちらの構築方法も時間と追加領域は `O(n + 1)` です。構築後は走査用の順序と区間だけを保持するため、元の配列や `SubtreeIntervals` は破棄できます。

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

`run` が終わると集計は空に戻ります。3つの関数がそれぞれ `O(1)` なら、時間は `O(1 + n log(n + 1))`、集計を除く追加領域は `O(1)` です。

## run_with_reset

```text
template <typename Add, typename Reset, typename Answer>
void run_with_reset(Add &&add, Reset &&reset, Answer &&answer) const;
```

空の集計を用意します。`add(u)` と `answer(v)` の使い方は `run` と同じです。集計全体が不要になった時点で、引数なしの `reset()` が呼ばれます。ここで記録済みの答えを残し、集計だけを空に戻します。

`reset()` の呼び出し回数は森の葉の数に等しく、空の森では0回です。走査が終わると集計は空に戻ります。

各関数が `O(1)` なら、時間は `O(1 + n log(n + 1))`、集計を除く追加領域は `O(1)` です。`reset()` で毎回配列全体を初期化する場合は、その処理時間の合計も加わります。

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

同じ木で各部分木の最大値を求める場合は、ここまでの最大値だけを覚えておきます。値はすべて正なので、空の状態を `-1` とします。

```cpp
const std::array values{1, 4, 3, 2};
std::array<int, 4> maxima{};
int maximum = -1;
tree.run_with_reset(
    [&](int v) { maximum = std::max(maximum, values[v]); },
    [&] { maximum = -1; },
    [&](int v) { maxima[v] = maximum; });
```

結果は `{4, 4, 3, 2}` です。最大値を持つ頂点が外れたときに、次に大きい値を探す処理は要りません。

[実行できる使用例](../Examples/dsu_on_tree_example.cpp) · [指定した深さの子孫を数えるVerify](../Verify/current/submissions/dsu_on_tree_count_descendants.cpp) · [最頻値のVerify](../Verify/current/submissions/dsu_on_tree_mode.cpp)

[アルゴリズム解説](algorithms/dsu_on_tree.md)
