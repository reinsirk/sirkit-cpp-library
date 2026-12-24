# 疎な0/1ナップサック

重さも価値も大きく、重さや価値を添字にした表が作りにくいときに使えます。各品物を1回まで選び、より軽くて価値が同じか高い候補があれば、重い方を捨てます。

[ナップサックの選び方](knapsack.md)で紹介する [Knapsack.cpp](../Algorithm/Knapsack.cpp) と、単独の [Sparse_Knapsack.cpp](../Algorithm/Sparse_Knapsack.cpp) のどちらでも使えます。

## `SparseKnapsack`

```text
struct SparseKnapsack::Item {
    std::uint64_t weight = 0, value = 0;
};
SparseKnapsack(std::uint64_t capacity, std::span<const SparseKnapsack::Item> items);
```

容量 `capacity` 以下の候補を前計算します。何も選ばないときの価値は0です。容量内で得られる最大価値が `std::uint64_t` を超えると `std::overflow_error` を送出します。

品物数を $n$、品物 $i$ の処理直前の候補数を $P_i$ とすると、$O(n\log(n+1)+\sum_i P_i)$ 時間・$O(n+\max_i P_i)$ 領域です。候補数は品物数に対して指数的に増える場合があります。

## `max_value`

```text
std::uint64_t max_value(std::uint64_t budget) const;
std::uint64_t max_value() const;
```

合計重量が `budget` 以下になる最大価値を返します。`budget` は前計算の `capacity` 以下で、省略時は `capacity` です。検査有効時に `capacity` を超えると `std::out_of_range` を送出します。最終候補数を $P$ とすると $O(1+\log(P+1))$ 時間です。

## `frontier`

```text
std::span<const SparseKnapsack::Item> frontier() const noexcept;
```

価値が正の候補を重さ・価値ともに昇順で参照できます。取得は $O(1)$ 時間です。参照先は本体が所有します。本体の破棄や代入後には取得済みの `std::span` を使わないでください。

```cpp
const std::vector<sirkit::SparseKnapsack::Item> items{{3, 4}, {5, 9}, {4, 7}};
const sirkit::SparseKnapsack knapsack(8, items);
assert(knapsack.max_value() == 13);
assert(knapsack.max_value(4) == 7);
```

[使用例](../Examples/sparse_knapsack_example.cpp) ／ [Verify](../Verify/current/submissions/sparse_knapsack_yuki626.cpp)

[アルゴリズム解説](algorithms/sparse_knapsack.md)
