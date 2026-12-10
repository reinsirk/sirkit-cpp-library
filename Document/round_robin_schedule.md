# 総当たり戦の組み合わせ

全員がほかの各選手と1回ずつ対戦します。1人が1ラウンドに行う試合は高々1つとして、最少ラウンド数の日程を作ります。

## 構築と日程の大きさ

```text
explicit RoundRobinSchedule(int players);
int size() const noexcept;
int round_count() const noexcept;
```

人数は0以上です。負の人数は `std::invalid_argument` です。`size()` は人数、`round_count()` はラウンド数を返します。0人・1人なら0、偶数人なら人数から1を引いた値、3人以上の奇数なら人数と同じです。

## ラウンドと相手の照会

```text
int partner(int round, int player) const;
int round_of(int u, int v) const;
```

ラウンドと選手の番号は0始まりです。`partner` は相手の番号を返し、指定した選手が休みなら `-1` です。`round_of` は2人の対戦ラウンドを返し、同じ選手を2回渡すと `-1` です。範囲外の番号は `std::out_of_range` です。

全操作は $O(1)$ 時間です。日程表を作らず、保持する情報は人数だけです。あるラウンドの試合を全部列挙するときは選手を順に調べ、`u < partner(r, u)` の組を採用すると、休みと重複を除けます。

## 使用例

```cpp
const sirkit::RoundRobinSchedule schedule(5);
assert(schedule.round_count() == 5);
assert(schedule.partner(0, 0) == -1);
assert(schedule.partner(0, 1) == 4);
assert(schedule.round_of(1, 4) == 0);
```

[使用例](../Examples/round_robin_schedule_example.cpp)・[Verify](../Verify/current/submissions/round_robin_schedule_arc208_d.cpp)

[アルゴリズム解説](algorithms/round_robin_schedule.md)
