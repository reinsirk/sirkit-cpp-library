# 左右の順序を保つ重み付きマッチング

左右の列から一つずつ位置を取った組を候補とします。左右の位置がともに狭義に増加するように候補を並べたとき、重みの合計が最大になる選び方を求めます。

## `maximum_weight_monotone_matching`

```text
WeightedMonotoneMatching maximum_weight_monotone_matching(std::span<const WeightedMatchEdge> edges)
```

`WeightedMatchEdge` に左右の位置 `left`、`right`（ともに `std::size_t`）と重み `weight`（`std::int64_t`）を指定します。候補はどの順で渡しても構いません。同じ `left` の候補を二つ選ぶことはできません。`right` も同様です。

戻り値の `weight` は重みの合計の最大値です。`indices` には選んだ候補の0始まりの入力添字が、左右の位置が増加する順に入ります。最適解が複数あればそのうち一つを返します。空の選択の重みは0です。入力が空のときも、すべての重みが0以下のときも最大値は0です。

異なる `right` の個数が `INT_MAX` を超えると `std::length_error`、最大値が `std::int64_t` に収まらないと `std::overflow_error` を送出します。`SKIP_RUNTIME_CHECKS` を定義した場合も同じです。

候補数を $n$ とすると、時間は $O((n+1)\log(n+2))$、領域は $O(n+1)$ です。

## 使用例

```cpp
const std::array edges{sirkit::WeightedMatchEdge{0, 2, 8},
                       sirkit::WeightedMatchEdge{1, 1, 6},
                       sirkit::WeightedMatchEdge{2, 2, 9}};
const auto answer = sirkit::maximum_weight_monotone_matching(edges);
assert(answer.weight == 15); // 2番目と3番目を選ぶ
```

[実装](../Algorithm/Weighted_Monotone_Matching.cpp)・[使用例の全体](../Examples/weighted_monotone_matching_example.cpp)

[アルゴリズム解説](algorithms/weighted_monotone_matching.md)
