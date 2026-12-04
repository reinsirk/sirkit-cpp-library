# 区間に点を置いて重みを最大化

整数座標 `0..n-1` から好きな点を選びます。選んだ点が一つでも入る区間の重みを一度ずつ加え、その合計を最大にします。点を一つも選ばない場合の合計は0です。

## `StabbingInterval`

`{left, right, weight}` で半開区間 `[left, right)` と重みを指定します。同じ区間を複数回指定した場合は、それぞれの重みを足します。空区間の重みは加算しません。

## `IntervalStabbingResult`

`weight` は最大の合計、`points` はそれを実現する点の昇順の列です。

## `maximize_interval_stabbing_weight(n, intervals)`

区間の右端を左から順に処理し、最後に選んだ点ごとの最良値を遅延セグメント木で管理します。区間が $m$ 個なら $O(1+(n+m)\log(n+2))$ 時間、$O(n+m+1)$ 領域です。

`0 <= left <= right <= n`、`0 <= n < INT_MAX` が必要です。途中の得点と遅延更新の累積値も `std::int64_t` に収めてください。

## `maximize_bounded_interval_stabbing_weight`

```text
IntervalStabbingResult maximize_bounded_interval_stabbing_weight(
    int point_count, std::span<const StabbingInterval> intervals, int max_points);
```

高々 `max_points` 個の相異なる点を選び、覆った区間の重みを一度ずつ足した最大値と、その値を実現する点の昇順列を返します。選ぶ点の候補は `0` から `point_count-1` です。点を選ばず最大値0になる場合は空の点列を返します。

点数に上限がある場合は `0 <= max_points` と非負の重みが必要です。空区間を除く全区間の重みの和を `std::int64_t` に収めてください。検査が有効なとき、負の上限や負の重みは `std::invalid_argument`、重みの合計の範囲超過は `std::overflow_error` です。座標域と区間端の制約は上と同じです。

区間数を $m$、正の重みを持つ非空区間の異なる右端の個数を $d$、非空区間の重みの合計を $W$ とします。時間は $O(1+m\log(m+1)+(m+d)\log(d+2)\log(W+2))$、領域は $O(1+m+d)$ です。点の候補を区間の右端の直前に絞るため、座標域の長さに比例する配列は作りません。

## 使用例

```cpp
const std::array<sirkit::StabbingInterval, 3> intervals{{
    {0, 3, 10},
    {1, 4, -10},
    {2, 5, 10},
}};
const auto result = sirkit::maximize_interval_stabbing_weight(5, intervals);
assert(result.weight == 20);
assert((result.points == std::vector<int>{0, 4}));

const std::array<sirkit::StabbingInterval, 3> positive{{
    {0, 3, 4}, {1, 4, 9}, {4, 5, 6},
}};
const auto bounded = sirkit::maximize_bounded_interval_stabbing_weight(5, positive, 1);
assert(bounded.weight == 13 && bounded.points.size() == 1);
```

[実装](../Algorithm/Weighted_Interval_Stabbing.cpp)・[使用例の全体](../Examples/weighted_interval_stabbing_example.cpp)・[点数上限なしのVerify](../Verify/current/submissions/weighted_interval_stabbing.cpp)・[点数上限ありのVerify](../Verify/current/submissions/weighted_interval_stabbing_bounded.cpp)

[アルゴリズム解説](algorithms/weighted_interval_stabbing.md)
