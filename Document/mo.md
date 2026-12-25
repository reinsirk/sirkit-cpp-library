# Mo 法による区間と長方形の集計

[Mo.cpp](../Algorithm/Mo.cpp) は問い合わせを並べ替え、要素の追加・削除が少なくなる順に処理します。値と集計状態は利用側で持ちます。

- 固定した配列の区間には `Mo::run` を使います。最大値など、要素の削除が難しい集計には `Mo::run_rollback` が使えます。要素の追加と状態の保存・復元だけで区間を作ります。
- 配列の点変更が途中に入るなら `MoWithUpdates` です。変更前後の値を保存し、変更を適用する処理と元に戻す処理を渡します。
- 固定した二次元配列の長方形には [Mo2D](mo_2d.md) を使います。マスを追加・削除する処理には行と列を渡します。

各操作の呼び出し方は `Mo.cpp` だけで動く[区間と長方形の使用例](../Examples/mo_example.cpp)を参照してください。木のパス上の頂点や辺を集計するときは、別ファイルの [TreeMo](tree_mo.md) を使います。

## 1次元配列の API

以下、Nは配列長、Qは照会数、Uは変更数、Bは使用ブロック幅、K=1+floor(N/B)です。

### Mo

```text
explicit Mo(std::int32_t n = 0);
```

長さnの静的な列への問い合わせを管理します。

**制約:** n>=0。

**計算量:** O(1)。

### MoWithUpdates

```text
explicit MoWithUpdates(std::int32_t n = 0);
```

点変更を含む長さnの列への問い合わせを管理します。

**制約:** n>=0。

**計算量:** O(1)。

### add_query

```text
std::size_t add_query(std::int32_t l, std::int32_t r);
// MoWithUpdatesのみ
std::size_t add_query(std::int32_t l, std::int32_t r, std::size_t time);
```

半開区間[l,r)を登録し、追加順の要求IDを返します。更新版の2引数形は現在の変更数を時刻にします。

**制約:** 0<=l<=r<=length()、指定時刻は記録済みの変更数以下。

**計算量:** 償却O(1)。

### add_update

```text
std::size_t add_update(std::int32_t pos); // MoWithUpdatesのみ
```

変更位置を登録して変更IDを返します。旧値・新値は利用側で保存します。

**制約:** 0<=pos<length()。

**計算量:** 償却O(1)。

### run（Mo）

```text
template<class Add, class Erase, class Answer>
Mo::Window run(Add&& add, Erase&& erase, Answer&& answer, std::int32_t b = 0) const;
template<class AddLeft, class AddRight, class EraseLeft, class EraseRight, class Answer>
Mo::Window run(AddLeft&& add_left, AddRight&& add_right, EraseLeft&& erase_left,
               EraseRight&& erase_right, Answer&& answer, std::int32_t b = 0) const;
```

区間を伸縮してanswer(要求ID)を呼び、最後のWindow{left,right}を返します。左右共通／別々のcallbackを選べます。

**制約:** 集計は空から開始し、callbackは後述の契約を満たすこと。b>=0、0は自動選択。

**計算量:** 並べ替えにO(Q log(Q+1)+log(N+1))時間・O(Q)領域。区間移動O(QB+NK+Q)回とcallbackの費用。

### run_rollback

```text
template<class Add, class Snapshot, class Rollback, class Reset, class Answer>
void run_rollback(Add&& add, Snapshot&& snapshot, Rollback&& rollback,
                  Reset&& reset, Answer&& answer, std::int32_t b = 0) const;
template<class AddLeft, class AddRight, class Snapshot, class Rollback, class Reset, class Answer>
    requires std::is_invocable_v<Answer&, std::size_t>
void run_rollback(AddLeft&& add_left, AddRight&& add_right, Snapshot&& snapshot,
                  Rollback&& rollback, Reset&& reset, Answer&& answer,
                  std::int32_t b = 0) const;
```

Moだけの巻き戻し版です。最大値や最頻値のように削除しにくい集計に使います。各照会で`snapshot()`、要素の追加、`answer(要求ID)`、`rollback()`の順に呼び、終了時の集計は空です。

**制約:** 集計は空から開始し、callbackは後述の契約を満たすこと。b>=0、0は自動選択でrunと同じ幅を使う。

**計算量:** 並べ替えはrunと同じ。追加O(QB+NK+Q)回、snapshot・rollbackは各Q回、resetは最大K回とcallbackの費用。

### run（MoWithUpdates）

```text
template<class Add, class Erase, class Apply, class Undo, class Answer>
MoWithUpdates::State run(Add&& add, Erase&& erase, Apply&& apply, Undo&& undo,
                         Answer&& answer, std::int32_t b = 0) const;
template<class AddLeft, class AddRight, class EraseLeft, class EraseRight,
         class Apply, class Undo, class Answer>
MoWithUpdates::State run(AddLeft&& add_left, AddRight&& add_right, EraseLeft&& erase_left,
                         EraseRight&& erase_right, Apply&& apply, Undo&& undo, Answer&& answer,
                         std::int32_t b = 0) const;
```

区間と時刻を動かし、最後のState{left,right,time}を返します。

**制約:** 集計は空、外部の値は時刻0。callbackは後述の契約を満たすこと。b>=0。

**計算量:** 並べ替えは静的版と同じ。移動O(QB+NK+UK²+Q)回とcallbackの費用。

### order

```text
std::vector<std::size_t> order(std::int32_t b = 0) const;
```

runの処理順の要求IDを返します。要求ID自体は変えません。

**制約:** b>=0。

**計算量:** O(Q log(Q+1)+log(N+1))時間・O(Q)領域。

### block_size

```text
std::int32_t block_size(std::int32_t b = 0) const;
```

処理に使う正のブロック幅を返します。引数bが0なら幅を自動で選びます。

**制約:** b>=0。

**計算量:** O(log(N+1))。

### length

```text
std::int32_t length() const noexcept;
```

配列長を返します。

**制約:** 追加の制約はありません。

**計算量:** O(1)。

### query_count

```text
std::size_t query_count() const noexcept;
```

問い合わせ数を返します。

**制約:** 追加の制約はありません。

**計算量:** O(1)。

### update_count

```text
std::size_t update_count() const noexcept; // MoWithUpdatesのみ
```

変更数を返します。

**制約:** 追加の制約はありません。

**計算量:** O(1)。

### empty

```text
bool empty() const noexcept;
```

問い合わせがなければtrueです。

**制約:** 追加の制約はありません。

**計算量:** O(1)。

### query

```text
Mo::Query Mo::query(std::size_t id) const;
MoWithUpdates::Query MoWithUpdates::query(std::size_t id) const;
```

区間の両端を持つ `Mo::Query{left, right}` を値で返します。更新版の戻り値は時刻も含む `MoWithUpdates::Query{left, right, time}` です。

**制約:** id<query_count()。

**計算量:** O(1)。

### queries

```text
std::span<const Mo::Query> Mo::queries() const noexcept;
std::span<const MoWithUpdates::Query> MoWithUpdates::queries() const noexcept;
```

問い合わせ記録の読み取り専用viewを返します。

**制約:** viewの寿命は後述の所有契約に従います。

**計算量:** O(1)。

### update_position

```text
std::int32_t update_position(std::size_t id) const; // MoWithUpdatesのみ
```

変更IDの位置を返します。

**制約:** id<update_count()。

**計算量:** O(1)。

### updates

```text
std::span<const std::int32_t> updates() const noexcept; // MoWithUpdatesのみ
```

変更位置の読み取り専用viewを返します。

**制約:** viewの寿命は後述の所有契約に従います。

**計算量:** O(1)。

### reserve_queries

```text
void reserve_queries(std::size_t cap);
```

問い合わせ記録の容量を予約します。

**制約:** 容量上限以下。

**計算量:** 再確保時O(Q)、確保済みならO(1)。

### reserve_updates

```text
void reserve_updates(std::size_t cap); // MoWithUpdatesのみ
```

変更記録の容量を予約します。

**制約:** 容量上限以下。

**計算量:** 再確保時O(U)、確保済みならO(1)。

### clear_requests

```text
void clear_requests() noexcept;
```

長さを保ち全記録を消します。

**制約:** 取得済みIDとviewは無効になります。

**計算量:** O(Q+U+1)の上界。

### reset

```text
void reset(std::int32_t n = 0);
```

指定した長さで全記録を消して再初期化します。

**制約:** n>=0。

**計算量:** 旧記録の破棄を含めO(Q+U+1)の上界。

### clear

```text
void clear() noexcept;
```

長さ0・記録なしに戻します。

**制約:** 取得済みIDとviewは無効になります。

**計算量:** O(Q+U+1)の上界。

### swap

```text
void Mo::swap(Mo& other) noexcept;
void MoWithUpdates::swap(MoWithUpdates& other) noexcept;
```

長さと全記録の所有権を交換します。

**制約:** 追加の制約はありません。

**計算量:** O(1)。

## 区間和と最大値の使用例

同じ区間の和を `run` で、最大値を `run_rollback` で調べます。処理順が変わっても答えを登録順に取り出せるように、`add_query` が返す ID を添字にします。

```cpp
const std::vector<std::int64_t> a{2, 7, 1, 8};
sirkit::Mo mo(4);
const auto q = mo.add_query(1, 4);
std::int64_t sum = 0;
std::vector<std::int64_t> answers(mo.query_count());
mo.run([&](std::int32_t i) { sum += a[i]; },
       [&](std::int32_t i) { sum -= a[i]; },
       [&](std::size_t id) { answers[id] = sum; });
assert(answers[q] == 16);
std::int64_t best = 0, saved = 0;
mo.run_rollback([&](std::int32_t i) { best = std::max(best, a[i]); },
                [&] { saved = best; }, [&] { best = saved; }, [&] { best = 0; },
                [&](std::size_t id) { answers[id] = best; });
assert(answers[q] == 8);
```

## 更新版・巻き戻し版とcallback

時刻tは最初のt変更を適用した状態で、0が変更前です。更新版のrunには伸縮callbackに続けて`apply(change_id,left,right)`・`undo(change_id,left,right)`・answerを渡します。左右共通の形は`run(add,erase,apply,undo,answer,b=0)`です。変更対象が現在の区間内なら、古い寄与を除き、値を変更して新しい寄与を加えます。区間外なら値だけを変更します。

実行前に集計を空にし、更新版では配列を時刻0に戻しておきます。runは静的版でWindow{left,right}、更新版でState{left,right,time}を返します。外部の配列と集計には実行後の状態が残ります。要求がなければ全フィールドが0になり、更新callbackも呼びません。再実行前には利用側で初期状態へ戻してください。

巻き戻し版の`rollback()`は直前の`snapshot()`の状態へ戻します。保存は同時に1つだけで、snapshotは空またはblock右側だけを持つ状態で呼びます。`add_left(i)`は区間の左端へ、`add_right(i)`は右端へ追加します。`reset()`は右側を伸ばしたblockの処理後に呼び、集計を空へ戻します。各blockで1回以内なので、O(N)の初期化でも合計O(NK)です。answerはleft block、right昇順、要求IDの順に呼びます。

callbackはlvalueとして呼べる必要があり、保持・コピーはしません。実行中に本体を追加・clear・移動しないでください。作業領域はcallbackを呼ぶ前に確保します。callback例外では本体記録を維持しますが、外部状態は巻き戻しません。

## 計算量と前提

Nは配列長、Qは照会数、Uは変更数、Bはブロック幅、K=1+floor(N/B)です。並べ替えはO(Q log(Q+1)+log(N+1))時間・O(Q)領域。sort以外の区間移動・追加はO(QB+NK+Q)回で、更新版は時刻移動O(UK²)回が加わります。各callbackの費用は別途必要です。

自動幅は1以上N以下で、N=0では1です。静的版と巻き戻し版はfloor(sqrt(2N²/max(1,Q)))を整数演算で求め、概ねO(N sqrt(Q)+Q)回の移動です。更新版は移動回数の見積り(2/3)QB+N²/(2B)+UN²/B²を最小にする幅で、Q=0を1として、4QB³≥3N²B+12UN²となる最小のBを倍精度の二分探索で求めます。N・Q・Uが同程度なら概ねO(N^(5/3))回です。自動幅が常に最適とは限りません。正のbで手動指定できます。

長さ・端点・変更位置・幅はint32_t、要求ID・変更ID・時刻はsize_tです。`0<=l<=r<=N`を守り、空区間も使えます。IDは並べ替えで変わらず、記録を消すと無効です。記録追加は償却O(1)、件数・記録取得はO(1)、reserveは再確保時O(Q)／O(U)です。

コピーはO(Q+U)で独立、代入は失敗時に元内容を保持します。move・swapはO(1)、move元は長さ0で再利用できます。spanは正常な追加・容量変更・clear・代入・所有権移動まで有効で、確保失敗時は維持します。`SKIP_RUNTIME_CHECKS`で入力検査を省き、容量・自動幅・0除算回避の保護は維持します。

主Verifyは[Static Range Count Distinct](https://judge.yosupo.jp/problem/static_range_count_distinct)、左右別callbackは[Static Range Inversions Query](https://judge.yosupo.jp/problem/static_range_inversions_query)、更新版は[Point Set Range Frequency](https://judge.yosupo.jp/problem/point_set_range_frequency)、巻き戻し版は[Static Range Mode Query](https://judge.yosupo.jp/problem/static_range_mode_query)です。

[アルゴリズム解説](algorithms/mo.md)
