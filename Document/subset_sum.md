# 部分和の復元と数え上げ

[Subset_Sum.cpp](../Algorithm/Subset_Sum.cpp) では目標値と要素数に応じて2通りの方法を選べます。

- 非負整数列で目標値が小さいなら `subset_sum` でその和を作る添字を1組復元できます。
- 要素が44個以下なら、負数を含む場合や目標値が大きい場合も [半分全列挙の MeetInMiddleSubsetSum](subset_sum_meet_in_middle.md) を使えます。`select_max_at_most` は上限以下の最大の和と選んだ添字のビットマスクを返し、該当する部分集合がなければ `std::nullopt` を返します。和が上限以下の選び方は `count_at_most`、指定した和になる選び方は `count_exact` で数えます。

非負整数列の総和が小さいときは、[部分和表](subset_sum_table.md) を作ると、全ての目標値について作れるかどうかをまとめて調べられます。各目標値を初めて作れる接頭辞の長さも取得できます。

```cpp
const std::vector<std::size_t> values{2, 4, 9};
const auto chosen = sirkit::subset_sum(values, 11);
assert((chosen && *chosen == std::vector<std::size_t>{0, 2}));

const std::array<std::int64_t, 4> weights{5, -2, 5, 3};
const sirkit::MeetInMiddleSubsetSum sums(weights);
assert(sums.count_exact(3) == 3); // 3、1つ目の5と-2、2つ目の5と-2
```

## `subset_sum`

```text
std::optional<std::vector<std::size_t>> subset_sum(
    std::span<const std::size_t> values, std::size_t target);
```

合計が `target` になる0始まりの添字を昇順で返します。例で選ぶのは添字0の値2と添字2の値9です。同じ値が複数あれば、異なる添字の要素として扱います。各添字は高々1回です。

解がなければ `std::nullopt`、目標0なら値を持つ空列です。添字の列を参照する前に解の有無を確認します。要素数を $n$、目標値を $S$ として $O(n(1+S/64)+S)$ 時間・$O(S+1)$ 領域です。目標値が大きいほど作業用の配列も大きくなるので、利用可能な時間と領域を見積もってください。

[使用例](../Examples/subset_sum_example.cpp) ／ [Verify](../Verify/current/submissions/subset_sum_cards.cpp)

[アルゴリズム解説](algorithms/subset_sum.md)
