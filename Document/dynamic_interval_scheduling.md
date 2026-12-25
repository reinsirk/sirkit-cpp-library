# 動的区間スケジューリング

1台の設備に予約を追加・削除しながら、重ならずに選べる最大件数を調べます。全体の最大件数は定数時間で取得できます。指定した時間帯に収まる予約だけを対象にしたり、選んだ予約のIDを取り出したりすることもできます。

```cpp
const std::vector<std::pair<std::int64_t, std::int64_t>> jobs{{0, 4}, {1, 2}, {4, 6}};
sirkit::DynamicIntervalScheduling bookings(4, jobs);
const int id = bookings.insert(2, 4);
assert(bookings.max_count() == 3);
assert((bookings.schedule() == std::vector{1, id, 2}));
assert(bookings.max_count(2, 6) == 2);
bookings.erase(id);
assert(bookings.max_count() == 2);
```

[原本](../DataStructure/Dynamic_Interval_Scheduling.cpp)には `sirkit::DynamicIntervalScheduling` が入っています。[使用例](../Examples/dynamic_interval_scheduling_example.cpp)も参照してください。区間が変わらないときや、重みの合計を最大化したいときは[静的な区間スケジューリング](interval_scheduling.md)を使えます。

## 構築

```text
explicit DynamicIntervalScheduling(int capacity, std::span<const std::pair<std::int64_t, std::int64_t>> intervals = {});
```

`capacity` は同時に登録できる最大件数 $n$ です。初期区間 $m$ 件には入力順に `0` から `m-1` までのIDを付けます。元の列は構築後に変更・破棄できます。

各区間は `left < right` を満たす半開区間 `[left, right)` です。同じ区間を複数登録できます。`[1, 2)` と `[2, 4)` のように端点で接する区間は両方とも選べます。

`capacity < 1` または $m>n$ なら `std::length_error` を送出します。構築には $O((m+1)\log(n+1))$ 時間、更新中の一時領域を含めて $O(n)$ 領域を使います。

## `insert`

```text
int insert(std::int64_t left, std::int64_t right);
```

`[left, right)` を登録し、`0` 以上 `capacity()` 未満のIDを返します。満杯なら `std::length_error` を送出します。償却 $O(\log^3(n+1))$ 時間です。

## `erase`

```text
void erase(int id);
```

登録中のIDを指定して1件削除します。償却 $O(\log^3(n+1))$ 時間です。

**削除したIDは再利用します。** 同じIDを再び受け取った後、そのIDは新しい区間を指します。

## `size`、`capacity`、`contains`

```text
int size() const noexcept;
int capacity() const noexcept;
bool contains(int id) const noexcept;
```

`size` は登録件数、`capacity` は定員を返します。`contains` が `true` を返すのは登録中のIDだけです。範囲外のIDには `false` を返します。いずれも $O(1)$ 時間です。

## `max_count`

```text
int max_count() const noexcept;
int max_count(std::int64_t left, std::int64_t right) const;
```

重ならずに選べる区間の最大個数を返します。引数なしなら全体を $O(1)$ 時間で、範囲を指定すると `[left, right)` に丸ごと収まる区間だけを $O(\log^2(n+1))$ 時間で調べます。空の範囲では `0` です。

## `schedule`

```text
std::vector<int> schedule() const;
std::vector<int> schedule(std::int64_t left, std::int64_t right) const;
```

`max_count` と同じ対象から最大個数を選び、IDを時刻順に返します。次に選べる区間のうち最も早く終わる区間を選び、同時に終わる場合はIDが小さい方を優先します。返す個数を $k$ とすると、計算時間は $O((k+1)\log(n+1))$、返り値の領域は $O(k)$ です。

## 検査と例外

通常版は登録区間の `left >= right`、照会範囲の `left > right` に対して `std::invalid_argument` を送出します。登録していないIDの削除には `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義するとこの3つの検査を省くため、呼び出し側で条件を満たしてください。件数の上限は両設定で検査します。

追加・削除時に例外が発生しても、それまでの登録内容とIDを保ちます。償却時間は有効な更新を続けた場合の保証です。1回の更新で全体を作り直すことがあります。

## コピーと移動

```text
DynamicIntervalScheduling(const DynamicIntervalScheduling &other);
DynamicIntervalScheduling(DynamicIntervalScheduling &&other) noexcept;
DynamicIntervalScheduling &operator=(DynamicIntervalScheduling other) noexcept;
```

コピー後は同じIDで独立に更新できます。コピーには $O(n\log(n+1))$ 時間と $O(n)$ 領域が必要です。移動構築は $O(1)$ 時間で、移動元は定員を保ったまま空になります。

代入では置き換えるデータの破棄時間もかかります。値渡しの引数を作る段階でコピーが失敗した場合、代入先の状態は変わりません。

[アルゴリズム解説](algorithms/dynamic_interval_scheduling.md)
