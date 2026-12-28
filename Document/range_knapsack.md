# 区間ごとの0/1ナップサック

[range_knapsack](../Algorithm/Range_Knapsack.cpp) は、品物の列に対して選べる区間と容量を変えながら最大価値を求める関数です。照会をまとめて渡すと同じ分割点をまたぐ区間で計算結果を共有できるので、容量が小さく照会が多い場合に向いています。

```cpp
const std::vector<sirkit::RangeKnapsackItem> items{{2, 5}, {3, 8}, {1, 4}, {0, 2}};
const std::vector<sirkit::RangeKnapsackQuery> queries{
    {0, 3, 3}, {1, 4, 3}, {2, 4, 0}
};
const auto values = sirkit::range_knapsack(items, queries); // {9, 10, 2}
```

## `RangeKnapsackItem`

```text
struct RangeKnapsackItem {
    std::size_t weight;
    std::int64_t value;
};
```

品物1個の重さと価値です。重さ0の品物も1回まで選べます。負の価値を指定しても、選ばない方が得なので答えには影響しません。

## `RangeKnapsackQuery`

```text
struct RangeKnapsackQuery {
    std::size_t left, right, capacity;
};
```

選べる品物の範囲を0始まりの半開区間 `[left,right)` で指定します。`capacity` は合計重量の上限です。空区間や容量0も指定できます。

## `range_knapsack`

```text
std::vector<std::int64_t> range_knapsack(
    std::span<const RangeKnapsackItem> items,
    std::span<const RangeKnapsackQuery> queries);
```

各照会で区間内の品物をそれぞれ高々1回選び、容量以内で得られる最大価値を照会順に返します。何も選ばないときの価値は0です。照会ごとに同じ品物を使えます。

`left <= right <= items.size()` を満たしてください。通常版では範囲外の指定に対して `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義するとこの検査を省きます。

いずれかの答えが `std::int64_t` の上限を超えると `std::overflow_error` を送出します。全品の価値を合計すると上限を超える場合でも、各照会の答えが収まれば計算できます。

空区間、品物1個の区間、容量0の場合は容量ごとの表を使いません。容量が7以上で、区間内で価値が正の品物をすべて選べる場合も累積和で答えます。それ以外では必要な表を確保できることが前提です。表の要素数が実装の上限を超えると `std::length_error` を送出します。

品物数を $n$、照会数を $q$、最大容量を $K$ とします。時間は $O(1+(K+1)(n\log(n+1)+q))$、領域は $O(1+n+q+(K+1)\min(n,q))$ です。すべての照会に表を使わずに答えられるときは、時間も領域も $O(1+n+q)$ です。

x86-64のGCC・Clangでは、表の更新と左右の合算にAVX2向けの処理を使えます。条件はCPUがAVX2に対応し、正の価値の総和が `std::int64_t` に収まることです。`SIRKIT_DISABLE_SIMD` を定義すると標準C++の処理だけを使います。

[使用例](../Examples/range_knapsack_example.cpp) ／ [Verify](../Verify/current/submissions/range_knapsack.cpp) ／ [個数制限付きナップサック](knapsack.md)

[アルゴリズム解説](algorithms/range_knapsack.md)
