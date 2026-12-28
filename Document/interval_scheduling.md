# 区間スケジューリング

1台で処理できる仕事を、時間が重ならないように選びます。全体から一度選ぶなら個数と重みの合計のどちらも最大化できます。仕事の一覧を固定し、時間帯を変えて何度も最大個数を求めるなら `StaticIntervalScheduling` を使います。

## 区間の指定

```text
ScheduleInterval{left, right, weight = 1}
ScheduleQuery{left, right}
```

- 仕事は空でない半開区間 `[left, right)` です。終了時刻と次の開始時刻が同じなら両方を選べます。
- 照会する時間帯も半開区間です。`left == right` なら答えは0です。
- 端点と重みは `std::int64_t` です。仕事数を $n$ とします。最適解が複数あればそのうち一つを返します。

## `interval_schedule_max_count`

```text
std::vector<std::size_t> interval_schedule_max_count(std::span<const ScheduleInterval> intervals)
```

重みを無視し、最大個数の仕事を選びます。元の配列の0始まりの添字を実行順に返します。64ビット固定で $O(n+1)$ 時間・領域です。

## `interval_schedule_max_weight`

```text
WeightedIntervalSchedule interval_schedule_max_weight(std::span<const ScheduleInterval> intervals)
```

重みの合計を最大化します。`weight` は合計、`indices` は元の添字を実行順に並べた配列です。何も選ばないこともでき、最大の合計が0なら空の配列を返します。合計が `std::int64_t` の上限を超えると `std::overflow_error` を送出します。64ビット固定で $O(n+1)$ 時間・領域です。

## `StaticIntervalScheduling`

```text
explicit StaticIntervalScheduling(std::span<const ScheduleInterval> intervals = {})
```

仕事の重みを無視し、指定した時間帯に丸ごと収まる仕事を選ぶための索引を作ります。$n \leq \mathrm{INT\_MAX}$ が必要です。構築後に元の配列を保持する必要はありません。コピーは独立し、移動元は空になります。

64ビット時刻と固定幅の添字を使い、構築は $O(n+1)$ 時間・領域です。以下の計算量も同じ前提です。

## `size` と `empty`

```text
int size() const
bool empty() const
```

入力した仕事の数と、それが0かどうかを返します。同じ区間も別々に数えます。各 $O(1)$ 時間です。

## `max_count`

```text
int max_count() const
int max_count(std::int64_t left, std::int64_t right) const
```

全体、または `left` 以降に始まり `right` までに終わる仕事の中で、選べる最大個数を返します。各 $O(1)$ 時間です。

## `max_counts`

```text
std::vector<int> max_counts(std::span<const ScheduleQuery> queries) const
```

$q$ 件の時間帯に対する最大個数を入力順に返します。$O(q+1)$ 時間で、結果に $O(q+1)$ 領域を使います。

## `schedule`

```text
std::vector<int> schedule() const
std::vector<int> schedule(std::int64_t left, std::int64_t right) const
```

`max_count` と同じ範囲で、最大個数を達成する元の添字を実行順に返します。選ぶ仕事の数を $k$ として、$O(k+1)$ 時間・領域です。

## 使用例

```cpp
const std::array jobs{
    sirkit::ScheduleInterval{0, 2, 3},
    sirkit::ScheduleInterval{1, 4, 10},
    sirkit::ScheduleInterval{2, 4, 4},
};
const sirkit::StaticIntervalScheduling index(jobs);
assert(index.max_count() == 2);
assert((index.schedule(2, 4) == std::vector<int>{2}));
const std::array windows{sirkit::ScheduleQuery{0, 4}, sirkit::ScheduleQuery{1, 3}};
assert((index.max_counts(windows) == std::vector<int>{2, 0}));
assert(sirkit::interval_schedule_max_weight(jobs).weight == 10);
```

追加や削除がある場合は、[1台の動的版](dynamic_interval_scheduling.md)と[2台の動的版](dynamic_two_machine_interval_scheduling.md)があります。

[実装](../Algorithm/Interval_Scheduling.cpp)・[使用例の全体](../Examples/interval_scheduling_example.cpp)

[アルゴリズム解説](algorithms/interval_scheduling.md)
