# セグメント木上の分割統治

`sirkit::SegmentTreeDivideConquer<Event>` に操作とその有効期間を登録すると、各時刻で有効な操作だけを適用した状態で照会できます。操作を任意の順で適用でき、直前の操作を取り消せる場合や、保存した状態へ戻せる場合に使います。

たとえば、時刻ごとに有効な値の合計を求めます。時刻2では4と7がともに有効なので、合計は11です。

```cpp
sirkit::SegmentTreeDivideConquer<int> timeline(5);
timeline.add(0, 3, 4);
timeline.add(2, 5, 7);
timeline.add(3, 4, -2);
int sum = 0;
std::vector<int> sums(timeline.time_count());
timeline.run([&](int x) { sum += x; },
             [&](int x) { sum -= x; },
             [&](int t) { sums[t] = sum; });
assert((sums == std::vector{4, 4, 11, 5, 7}));
assert(sum == 0);
```

無向グラフの辺を追加・削除しながら連結性を調べる用途には、[オフライン動的連結性](offline_dynamic_connectivity.md)も使えます。

## 構築

```text
explicit SegmentTreeDivideConquer(int time_count);
```

時刻数を $T$ として、0以上 $T$ 未満の整数時刻を扱います。`time_count` が負なら `std::length_error` を送出します。構築は $O(1)$ 時間・領域です。

`Event` は操作1件を表すオブジェクト型で、コピー構築が可能か、ムーブ構築が `noexcept` である必要があります。以下では登録件数を $N$ とし、操作1件の保存・移動・破棄にかかる時間と領域を $O(1)$ とします。

## `add`

```text
void add(int left, int right, Event event);
```

半開区間 `[left, right)` で有効な操作を値で保存します。空区間は無視し、同じ操作を複数回登録した場合はその回数だけ適用します。登録は1件あたり償却 $O(1)$ 時間です。

`0 <= left <= right <= T` を満たしてください。範囲が不正なとき、通常版は `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` で省くのはこの検査だけです。

## 実行時の共通事項

`run` と `run_with_rollback` は登録内容を保ったまま何度でも実行できます。コールバックは左辺値として呼び出します。実行中に登録内容や容量を変更しないでください。

- `apply(const Event &event)` で状態を更新します。適用順は保証しません。どの順に適用しても照会の答えが同じになるようにしてください。操作への参照は登録内容の変更や再確保、オブジェクトの破棄で無効になることがあります。
- `answer(int t)` は時刻の昇順に各1回呼びます。その時刻で有効な各登録をちょうど1回ずつ適用した状態から答えを読み取り、状態は変更しないでください。有効な操作がない時刻も照会します。$T=0$ ならどの関数も呼びません。
- 取り消しと復元で例外を送出しないでください。ほかの関数が例外を送出した場合は、それまでの操作を巻き戻してから例外を伝えます。出力済みの答えはそのまま残ります。

コールバックの処理を除くと、どちらも $O(1+T+N\log(T+1))$ 時間、$O(1+T+N)$ の作業領域を使います。時刻の範囲が広いときは、照会する時刻だけに昇順で番号を付けてください。各端点を「その端点より前にある照会の数」に置き換えれば、$T$ を照会数に抑えられます。

## `run`

```text
template <class Apply, class Undo, class Answer>
void run(Apply &&apply, Undo &&undo, Answer &&answer) const;
```

正常に完了した `apply` を逆順に1件ずつ取り消します。状態が変わらなかった場合も `undo` を1回呼ぶため、履歴を使うときはその分も記録してください。`apply` が例外を送出した回は取り消さないので、その回の変更を残さないでください。

`undo(event)` が呼べればこちらを優先し、呼べなければ `undo()` を使います。たとえば `undo(int k = 1)` の引数が取り消す件数なら、`[&] { state.undo(); }` を渡すと毎回1件ずつ取り消せます。

`apply` と `undo` はそれぞれ $O(N\log(T+1))$ 回、`answer` は $T$ 回呼びます。

## `run_with_rollback`

```text
template <class Snapshot, class Apply, class Rollback, class Answer>
void run_with_rollback(Snapshot &&snapshot, Apply &&apply, Rollback &&rollback, Answer &&answer) const;
```

適用前に `snapshot()` の戻り値を値で保持し、`rollback` へムーブして渡すことで操作をまとめて取り消します。[巻き戻せるUnion Find](rollback_union_find.md)なら、`get_state()` で履歴の位置を記録し、`rollback(saved)` でその位置に戻せます。

保存は入れ子になります。それぞれの保存位置に戻せるようにしてください。`snapshot` は失敗しても状態を変えず、`rollback` は `apply` が途中で例外を送出した場合も保存時の状態を復元できる必要があります。

`apply` は $O(N\log(T+1))$ 回、`answer` は $T$ 回、`snapshot` と `rollback` はそれぞれ $O(T)$ 回呼びます。同時に保持する戻り値は $O(\log(T+1))$ 個です。

## `time_count`、`size`

```text
int time_count() const noexcept;
std::size_t size() const noexcept;
```

`time_count` は時刻数 $T$、`size` は空区間を除く登録件数 $N$ を返します。いずれも $O(1)$ 時間です。

## `reserve`、`clear`

```text
void reserve(std::size_t n);
void clear() noexcept;
```

`reserve` は操作を `n` 件保存できる容量を確保し、内部の配列の上限を超える場合は `std::length_error` を送出します。`clear` は時刻数と容量を保って全件を削除します。いずれも $O(N+1)$ 時間です。

## コピーと移動

```text
SegmentTreeDivideConquer(const SegmentTreeDivideConquer &) requires std::is_copy_constructible_v<Event>;
SegmentTreeDivideConquer(SegmentTreeDivideConquer &&other) noexcept;
SegmentTreeDivideConquer &operator=(SegmentTreeDivideConquer other) noexcept;
```

`Event` をコピー構築できれば、$O(N+1)$ 時間・領域で登録内容を複製できます。移動構築は $O(1)$ 時間です。移動元は時刻数を保ち、登録件数は0になります。代入には元の登録内容を破棄する時間もかかります。

[原本](../Algorithm/Segment_Tree_Divide_Conquer.cpp) ／ [使用例](../Examples/segment_tree_divide_conquer_example.cpp) ／ [Verify](../Verify/current/submissions/segment_tree_divide_conquer.cpp)

[アルゴリズム解説](algorithms/segment_tree_divide_conquer.md)
