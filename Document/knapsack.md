# ナップサック

[Knapsack.cpp](../Algorithm/Knapsack.cpp) には個数制限付きナップサックと、各品物を1回まで選ぶ0/1ナップサックの関数・型が入っています。

- 容量が小さいときは `maximize_knapsack` で容量以下の最大価値を求めます。重さをちょうど指定するなら `maximize_exact_knapsack` です。どちらも品目ごとに個数の上限を指定できます。
- 0/1ナップサックで価値の合計が小さいときは [KnapsackByValue](knapsack_by_value.md) を使います。容量ごとの最大価値と、指定した価値を得るための最小重量を調べられます。
- 0/1ナップサックで重さも価値も大きいときは [SparseKnapsack](sparse_knapsack.md) で重さと価値の組を管理できます。計算時間は途中で残る候補数に依存します。

```cpp
const std::vector<sirkit::KnapsackItem> items{{2, 3, 3}, {5, 8}};
assert(sirkit::maximize_knapsack(7, items) == 11);
assert(!sirkit::maximize_exact_knapsack(3, items));

const std::vector<sirkit::KnapsackByValue::Item> by_value{{3, 4}, {5, 9}, {4, 7}};
assert(sirkit::KnapsackByValue(by_value).minimum_weight(11) == 7);

const std::vector<sirkit::SparseKnapsack::Item> sparse_items{{3, 4}, {5, 9}, {4, 7}};
assert(sirkit::SparseKnapsack(8, sparse_items).max_value() == 13);
```

## `KnapsackItem`

```text
struct KnapsackItem {
    std::size_t weight = 0;
    std::int64_t value = 0;
    std::size_t count = 1;
};
```

重さ・価値・個数上限です。価値は非負とし、重さ0と個数上限0も指定できます。各品目を1個まで選べる場合は `count` を省略します。途中で作れる選択の価値の総和が符号付き64ビットを超えると `std::overflow_error` です。

## `maximize_knapsack`

```text
std::int64_t maximize_knapsack(std::size_t capacity, std::span<const KnapsackItem> items);
```

合計重量が `capacity` 以下になる選び方のうち、最大の価値を返します。品目数 $n$、容量 $W$ に対して $O((n+1)(W+1))$ 時間・$O(W+1)$ 領域です。

## `maximize_exact_knapsack`

```text
std::optional<std::int64_t> maximize_exact_knapsack(
    std::size_t target, std::span<const KnapsackItem> items);
```

合計重量がちょうど `target` になる選び方のうち、最大の価値を返します。選び方がなければ `std::nullopt` です。品目数 $n$、指定重量 $W$ に対して $O((n+1)(W+1))$ 時間・$O(W+1)$ 領域です。

[3通りの使用例](../Examples/knapsack_example.cpp) ／ [Verify](../Verify/current/submissions/knapsack_01.cpp)

[アルゴリズム解説](algorithms/knapsack.md)
