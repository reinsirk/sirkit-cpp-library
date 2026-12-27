# 締切付きの仕事の動的スケジューリング

1日目から1日に1件まで仕事を選び、締切当日までに終えた仕事の報酬を受け取ります。`sirkit::DynamicDeadlineScheduling` は仕事を追加・削除・変更するたびに、報酬の最大合計とそれを達成する仕事の集合を更新します。

```cpp
const std::vector<std::pair<std::int64_t, std::int64_t>> jobs{{1, 6}, {2, 4}};
sirkit::DynamicDeadlineScheduling plan(3, jobs);
const int id = plan.insert(1, 8);
assert(plan.max_profit() == 12);
assert((plan.schedule() == std::vector{id, 1}));
plan.replace(0, 3, 6);
assert(plan.max_profit() == 18);
plan.erase(id);
assert(plan.max_profit() == 10);
```

仕事ごとに所要時間が異なり、仕事の一覧を固定して解く場合は[締切付きの仕事を選んで報酬を最大化](deadline_job_selection.md)を使えます。

## 構築

```text
explicit DynamicDeadlineScheduling(int capacity, std::span<const std::pair<std::int64_t, std::int64_t>> jobs = {});
```

`capacity` は同時に登録できる仕事の件数です。初期の仕事列 `jobs` に `(締切, 報酬)` の組を並べると、入力順に0からIDが付きます。同じ組にも別々のIDを付けます。構築後は入力列を変更・破棄できます。

締切と報酬は `std::int64_t` の全範囲で指定できます。締切が0以下の仕事も報酬が0以下の仕事も登録できますが、最適解には含めません。定員が $n$ 件なら、締切が $n$ 日目より後の仕事も $n$ 日目を締切として扱います。

初期の件数を $m$ とします。`0 <= m <= n <= INT_MAX / 2` を満たさない場合は `std::length_error` を送出します。構築時間は $O(n+1+m\log(n+1))$、更新中も含めた領域は $O(n+1)$ です。

## `insert`

```text
int insert(std::int64_t deadline, std::int64_t profit);
```

締切が `deadline` 日目、報酬が `profit` の仕事を登録し、0以上 `capacity()` 未満のIDを返します。満杯なら `std::length_error` を送出します。計算時間は最悪 $O(\log(n+1))$ です。

## `erase`、`replace`

```text
void erase(int id);
void replace(int id, std::int64_t deadline, std::int64_t profit);
```

`erase` で仕事を削除すると、そのIDは以降の `insert` で再利用します。`replace` はIDを保ったまま締切と報酬を変更します。どちらも1回あたり最悪 $O(\log(n+1))$ 時間です。

登録中のIDを指定してください。通常版は未登録のIDに対して `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` で省くのはこのID検査だけです。定員の検査と報酬の合計が上限を超えたかの判定はどちらの設定でも行います。

## `max_profit`

```text
std::int64_t max_profit() const;
```

現在の最大合計を $O(1)$ 時間で返します。何も選べないときは0です。最大合計が `std::int64_t` の上限を超えている間は、この関数が `std::overflow_error` を送出します。その間も仕事を更新でき、`schedule()` で最適解を取り出せます。

## `schedule`

```text
std::vector<int> schedule() const;
```

選んだ仕事のIDを実行順に返します。報酬が同じ仕事を入れ替えられる場合は小さいIDを優先して選びます。

実行順は締切の早い順で、締切が同じならIDの昇順です。先頭を1日目として順に実行すれば、どの仕事も締切に間に合います。計算時間と追加領域はともに $O(n+1)$ です。

## `size`、`capacity`、`contains`、`selected`

```text
int size() const noexcept;
int capacity() const noexcept;
bool contains(int id) const noexcept;
bool selected(int id) const noexcept;
```

`size` は登録件数、`capacity` は定員を返します。`contains` は登録中のIDに対して、`selected` は `schedule()` に含まれるIDに対して `true` を返します。範囲外のIDにはどちらも `false` です。いずれも $O(1)$ 時間です。

## コピーと移動

```text
DynamicDeadlineScheduling(const DynamicDeadlineScheduling &);
DynamicDeadlineScheduling(DynamicDeadlineScheduling &&other) noexcept;
DynamicDeadlineScheduling &operator=(DynamicDeadlineScheduling other) noexcept;
```

コピーは $O(n+1)$ 時間・領域で同じIDの独立した状態を作ります。移動構築は $O(1)$ 時間で、移動元は定員0の空の状態になります。代入には置き換えるデータの破棄時間もかかります。

[原本](../DataStructure/Dynamic_Deadline_Scheduling.cpp) ／ [使用例](../Examples/dynamic_deadline_scheduling_example.cpp) ／ [Verify](../Verify/current/submissions/dynamic_deadline_scheduling.cpp)

[アルゴリズム解説](algorithms/dynamic_deadline_scheduling.md)
