# 価値で添字を取る0/1ナップサック

容量が大きく、価値の合計が小さいときに使う0/1ナップサックです。各価値に必要な最小重量を前計算し、複数の容量を照会できます。

[ナップサックの選び方](knapsack.md)で紹介する [Knapsack.cpp](../Algorithm/Knapsack.cpp) と、単独の [Knapsack_By_Value.cpp](../Algorithm/Knapsack_By_Value.cpp) のどちらでも使えます。

## `KnapsackByValue`

```text
struct KnapsackByValue::Item {
    std::uint64_t weight = 0;
    std::size_t value = 0;
};
explicit KnapsackByValue(std::span<const KnapsackByValue::Item> items);
```

各品物を1回まで選びます。重さ0や価値0の品物も扱えます。何も選ばないと価値・重量は0です。品物が $n$ 個、価値の合計が $V$ なら $O((n+1)(V+1))$ 時間・$O(V+1)$ 領域です。表の要素数 $V+1$ が上限を超えると `std::length_error` を送出します。

## `minimum_weight`

```text
std::optional<std::uint64_t> minimum_weight(std::size_t value) const noexcept;
```

価値の合計がちょうど `value` になる最小重量を $O(1)$ 時間で返します。選び方がないか、最小重量が `std::uint64_t` に収まらなければ `std::nullopt` です。

## `max_value`

```text
std::size_t max_value(std::uint64_t budget) const noexcept;
```

合計重量が `budget` 以下になる最大価値を $O(\log(V+2))$ 時間で返します。

```cpp
const std::vector<sirkit::KnapsackByValue::Item> items{{3, 4}, {5, 9}, {4, 7}};
const sirkit::KnapsackByValue knapsack(items);
assert(knapsack.max_value(8) == 13);
assert(knapsack.minimum_weight(11) == 7);
```

[使用例](../Examples/knapsack_by_value_example.cpp) ／ [Verify](../Verify/current/submissions/knapsack_by_value_dp_e.cpp)

[アルゴリズム解説](algorithms/knapsack_by_value.md)
