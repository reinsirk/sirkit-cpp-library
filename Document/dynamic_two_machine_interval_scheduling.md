# 2台の動的区間スケジューリング

同じ性能の設備2台で、予約を何件まで受け付けられるかを調べます。同じ台には時間が重ならない予約だけを割り当てます。予約は随時追加・削除でき、全体の最大件数の取得は定数時間です。選んだ予約のIDを台ごとに取り出せます。

```cpp
const std::vector<std::pair<std::int64_t, std::int64_t>> jobs{{0, 3}, {1, 4}, {2, 5}};
sirkit::DynamicTwoMachineIntervalScheduling bookings(jobs);
assert(bookings.max_count() == 2);
const int id = bookings.insert(3, 5);
assert(bookings.max_count() == 3);
const auto plan = bookings.schedule();
assert((plan[0] == std::vector{1}));
assert((plan[1] == std::vector{0, id}));
assert(bookings.max_count(3, 5) == 1);
bookings.erase(id);
assert(bookings.max_count() == 2);
```

最初の3件は時刻2で重なるので、2件までしか選べません。追加した予約はID 0の予約が終わる時刻3に始まるので、同じ台で続けて受け付けられます。

[原本](../DataStructure/Dynamic_Two_Machine_Interval_Scheduling.cpp)と[使用例](../Examples/dynamic_two_machine_interval_scheduling_example.cpp)を参照してください。設備が1台のときは [`DynamicIntervalScheduling`](dynamic_interval_scheduling.md) を使えます。

## 構築

```text
explicit DynamicTwoMachineIntervalScheduling(
    std::span<const std::pair<std::int64_t, std::int64_t>> intervals = {},
    int capacity = std::numeric_limits<int>::max());
```

`intervals` に半開区間 `[left, right)` の両端を渡します。各区間の条件は `left < right` です。同じ区間を複数登録できます。初期区間 $m$ 件のIDは入力順で `0` から `m-1` までです。元の列は構築後に変更・破棄できます。

`capacity` は同時に登録できる最大件数です。省略すると `int` の最大値を使います。定員は事前に確保する領域の大きさには影響しません。定員が負または初期件数未満なら `std::length_error` を送出します。

構築時間は $O((m+1)\log(m+2))$ です。以下では**これまでに同時に登録した件数の最大値**を $n$ とします。更新中の一時領域を含めて $O(n+1)$ 領域を使います。

## `insert`

```text
int insert(std::int64_t left, std::int64_t right);
```

`[left, right)` を登録し、`0` 以上 `capacity()` 未満のIDを返します。満杯なら `std::length_error` を送出します。償却 $O(\sqrt{n+1}\log(n+2))$ 時間です。

## `erase`

```text
void erase(int id);
```

登録中のIDを指定して1件削除します。削除したIDは再利用するので、次に同じIDを受け取ったら新しい予約を指します。償却 $O(\sqrt{n+1}\log(n+2))$ 時間です。

## `size`、`capacity`、`contains`

```text
int size() const noexcept;
int capacity() const noexcept;
bool contains(int id) const noexcept;
```

`size` は登録件数、`capacity` は定員を返します。`contains` は登録中のIDなら `true`、未登録や範囲外なら `false` を返します。いずれも $O(1)$ 時間です。

## `max_count`

```text
int max_count() const noexcept;
int max_count(std::int64_t left, std::int64_t right) const;
```

2台で選べる最大件数を返します。引数なしなら全体が対象で、計算時間は $O(1)$ です。範囲を指定すると `[left, right)` に丸ごと収まる予約だけを対象に、$O(\sqrt{n+1}\log(n+2))$ 時間で求めます。`left == right` なら0件です。

## `schedule`

```text
std::array<std::vector<int>, 2> schedule() const;
std::array<std::vector<int>, 2> schedule(std::int64_t left, std::int64_t right) const;
```

`max_count` と同じ条件で最大件数を達成する割り当てを1つ選び、台ごとにIDを時刻順に返します。2台とも使わない場合は両方の列が空です。

選んだ件数を $k$ とすると、全体からの復元には $O(1+k\log(2+n/(k+1)))$ 時間、範囲を指定するとさらに $O(\log(n+2))$ 時間かかります。返却用の列に合計 $O(k+1)$ 領域を使います。木の走査に必要な追加領域は $O(1)$ です。

## 検査と例外

通常版は登録区間の `left >= right` と照会範囲の `left > right` に対して `std::invalid_argument` を送出します。未登録のIDを削除すると `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義するとこれらの検査を省くため、呼び出し側で条件を満たしてください。定員は両設定で検査します。

追加・削除時に例外が発生しても、それまでの登録内容とIDは変わりません。償却時間は有効な更新を続けた場合の保証です。IDの管理表を拡張するときは1回の追加に $O(n+1)$ 時間かかることがあります。

## コピーと移動

```text
DynamicTwoMachineIntervalScheduling(const DynamicTwoMachineIntervalScheduling &other);
DynamicTwoMachineIntervalScheduling(DynamicTwoMachineIntervalScheduling &&other) noexcept;
DynamicTwoMachineIntervalScheduling &operator=(DynamicTwoMachineIntervalScheduling other) noexcept;
```

コピー後は同じIDで独立に更新できます。コピーに必要な時間と領域はともに $O(n+1)$ です。移動構築は $O(1)$ 時間で、移動元は定員を保ったまま空になります。

代入では置き換えるデータの破棄時間もかかります。値渡しの引数を作る段階でコピーが失敗した場合、代入先は変わりません。

[アルゴリズム解説](algorithms/dynamic_two_machine_interval_scheduling.md)
