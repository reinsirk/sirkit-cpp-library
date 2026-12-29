# Mo 法による区間と長方形の集計

[Mo.cpp](../Algorithm/Mo.cpp) は照会を並べ替え、要素の追加・削除が少なくなる順に処理します。値と集計状態は利用側で持ちます。

- 固定した配列の区間には `Mo::run` を使います。最大値など、要素の削除が難しい集計には `Mo::run_rollback` が使えます。要素の追加と状態の保存・復元だけで区間を作ります。
- 配列の点変更が途中に入るなら `MoWithUpdates` です。変更前後の値を保存し、変更を適用する処理と元に戻す処理を渡します。
- 固定した二次元配列の長方形には [Mo2D](mo_2d.md) を使います。マスを追加・削除する処理には行と列を渡します。

各操作の呼び出し方は `Mo.cpp` だけで動く[区間と長方形の使用例](../Examples/mo_example.cpp)を参照してください。木のパス上の頂点や辺を集計するときは、別ファイルの [TreeMo](tree_mo.md) を使います。

## 1次元配列の API

配列の長さを $N$、照会数を $Q$、変更数を $U$、ブロック幅を $B$ とします。左端が $N$ の空区間も含めると、左端を置けるブロックの数は $K=1+\lfloor N/B\rfloor$ です。

### Mo

```text
explicit Mo(std::int32_t n = 0);
```

長さ `n` の固定した配列に対する照会を管理します。

**制約:** `n >= 0`。

**計算量:** $O(1)$。

### MoWithUpdates

```text
explicit MoWithUpdates(std::int32_t n = 0);
```

長さ `n` の配列に対する照会と点変更を管理します。

**制約:** `n >= 0`。

**計算量:** $O(1)$。

### add_query

```text
std::size_t add_query(std::int32_t l, std::int32_t r);
// MoWithUpdates のみ
std::size_t add_query(std::int32_t l, std::int32_t r, std::size_t time);
```

半開区間 `[l, r)` の照会を登録し、登録順に 0 から振った ID を返します。更新版で `time` を省くと、直前までに登録した変更の数が照会の時刻になります。

**制約:** `0 <= l <= r <= length()`。指定した時刻は記録済みの変更数以下。

**計算量:** 償却 $O(1)$。

### add_update

```text
std::size_t add_update(std::int32_t pos); // MoWithUpdates のみ
```

変更する位置を登録し、登録順に 0 から振った変更 ID を返します。変更前後の値は呼び出し側で保存します。

**制約:** `0 <= pos < length()`。

**計算量:** 償却 $O(1)$。

### run（Mo）

```text
template<class Add, class Erase, class Answer>
Mo::Window run(Add&& add, Erase&& erase, Answer&& answer, std::int32_t b = 0) const;
template<class AddLeft, class AddRight, class EraseLeft, class EraseRight, class Answer>
Mo::Window run(AddLeft&& add_left, AddRight&& add_right, EraseLeft&& erase_left,
               EraseRight&& erase_right, Answer&& answer, std::int32_t b = 0) const;
```

区間の両端を動かし、各照会の区間に合わせて `answer(id)` を呼びます。戻り値は最後の区間 `Window{left, right}` です。要素の追加・削除の処理は左右で分けることもできます。

**制約:** 空の集計から始め、後述の条件を満たすコールバックを渡します。幅 `b` は 0 以上で、0 なら自動で選びます。

**計算量:** 整列に $O(Q\log(Q+1)+\log(N+1))$ 時間、$O(Q)$ 領域を使います。追加と削除は計 $O(QB+NK+Q)$ 回、`answer` は $Q$ 回です。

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

`Mo` で最大値や最頻値を求めるときなど、削除の処理が難しい場合に使えます。照会ごとに `snapshot()` で状態を保存し、不足分を追加して `answer(id)` を呼び、`rollback()` で元に戻します。終了時の集計は空です。

**制約:** 空の集計から始め、後述の条件を満たすコールバックを渡します。幅 `b` は 0 以上で、0 なら `Mo::run` と同じ幅を選びます。

**計算量:** 整列は `Mo::run` と同じです。追加は計 $O(QB+NK+Q)$ 回、`snapshot`・`answer`・`rollback` は各 $Q$ 回、`reset` は最大 $K$ 回です。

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

照会の時刻に合わせて変更を適用または取り消してから区間を動かし、`answer(id)` を呼びます。戻り値は最後の区間と時刻 `State{left, right, time}` です。

**制約:** 集計は空にし、配列を変更前の状態に戻しておきます。後述の条件を満たすコールバックと 0 以上の幅 `b` を渡します。

**計算量:** 整列は `Mo::run` と同じです。区間と時刻の移動は計 $O(QB+NK+UK^2+Q)$ 回、`answer` は $Q$ 回です。

### order

```text
std::vector<std::size_t> order(std::int32_t b = 0) const;
```

`run` が照会を処理する順に ID を返します。登録した ID は変わりません。ブロック番号は 0 から始め、左端のブロック番号の昇順に処理します。

- `Mo` では左端のブロック番号が偶数なら右端の昇順、奇数なら降順に並べます。
- `MoWithUpdates` では同じ規則で右端のブロック番号を並べます。両端のブロック番号の組が同じなら、番号の和が偶数のときは時刻の昇順、奇数のときは降順に並べます。
- ここまでで順序が決まらなければ、ID の昇順に並べます。`run_rollback` では右端の順序が常に昇順になるため、`order` と処理順が異なる場合があります。

**制約:** `b >= 0`。

**計算量:** $O(Q\log(Q+1)+\log(N+1))$ 時間、$O(Q)$ 領域。

### block_size

```text
std::int32_t block_size(std::int32_t b = 0) const;
```

照会の整列に使うブロック幅を返します。`b` が正ならその値を使い、0 なら自動で選びます。

**制約:** `b >= 0`。

**計算量:** $O(\log(N+1))$。

### length

```text
std::int32_t length() const noexcept;
```

配列長を返します。

**制約:** 追加の制約はありません。

**計算量:** $O(1)$。

### query_count

```text
std::size_t query_count() const noexcept;
```

照会数を返します。

**制約:** 追加の制約はありません。

**計算量:** $O(1)$。

### update_count

```text
std::size_t update_count() const noexcept; // MoWithUpdates のみ
```

変更数を返します。

**制約:** 追加の制約はありません。

**計算量:** $O(1)$。

### empty

```text
bool empty() const noexcept;
```

照会がなければ `true` を返します。変更だけを登録した状態でも `true` です。

**制約:** 追加の制約はありません。

**計算量:** $O(1)$。

### query

```text
Mo::Query Mo::query(std::size_t id) const;
MoWithUpdates::Query MoWithUpdates::query(std::size_t id) const;
```

区間の両端を持つ `Mo::Query{left, right}` を値で返します。更新版の戻り値は時刻も含む `MoWithUpdates::Query{left, right, time}` です。

**制約:** `id < query_count()`。

**計算量:** $O(1)$。

### queries

```text
std::span<const Mo::Query> Mo::queries() const noexcept;
std::span<const MoWithUpdates::Query> MoWithUpdates::queries() const noexcept;
```

登録した照会を読み取り専用の `std::span` で返します。

**制約:** 返した `std::span` の有効期間は後述します。

**計算量:** $O(1)$。

### update_position

```text
std::int32_t update_position(std::size_t id) const; // MoWithUpdates のみ
```

変更 ID に対応する配列上の位置を返します。

**制約:** `id < update_count()`。

**計算量:** $O(1)$。

### updates

```text
std::span<const std::int32_t> updates() const noexcept; // MoWithUpdates のみ
```

登録した変更位置を読み取り専用の `std::span` で返します。

**制約:** 返した `std::span` の有効期間は後述します。

**計算量:** $O(1)$。

### reserve_queries

```text
void reserve_queries(std::size_t cap);
```

照会記録の容量を予約します。

**制約:** `cap` は記録を保持する `std::vector` の `max_size()` 以下。

**計算量:** 領域を再確保するときは $O(Q)$、確保済みなら $O(1)$。

### reserve_updates

```text
void reserve_updates(std::size_t cap); // MoWithUpdates のみ
```

変更記録の容量を予約します。

**制約:** `cap` は記録を保持する `std::vector` の `max_size()` 以下。

**計算量:** 領域を再確保するときは $O(U)$、確保済みなら $O(1)$。

### clear_requests

```text
void clear_requests() noexcept;
```

配列の長さを保ったまま、照会と変更の記録をすべて消します。

**制約:** 取得済みの ID と `std::span` は無効になります。

**計算量:** $O(Q+U+1)$ です。

### reset

```text
void reset(std::int32_t n = 0);
```

すべての記録を消し、長さ `n` で初期化します。

**制約:** `n >= 0`。

**計算量:** 記録の破棄を含めて $O(Q+U+1)$ です。

### clear

```text
void clear() noexcept;
```

すべての記録を消し、長さを 0 に戻します。

**制約:** 取得済みの ID と `std::span` は無効になります。

**計算量:** $O(Q+U+1)$ です。

### swap

```text
void Mo::swap(Mo& other) noexcept;
void MoWithUpdates::swap(MoWithUpdates& other) noexcept;
```

長さと全記録の所有権を交換します。

**制約:** 追加の制約はありません。

**計算量:** $O(1)$。

## 区間和と最大値の使用例

同じ区間の和を `run` で、最大値を `run_rollback` で調べます。処理順が変わっても答えを登録順に取り出せるように、`add_query` が返す ID を添字にします。

```cpp
const std::vector<std::int64_t> a{2, 7, 1, 8};
sirkit::Mo mo(4);
const auto q = mo.add_query(1, 4);
std::int64_t sum = 0;
std::vector<std::int64_t> answers(mo.query_count());
mo.run([&](std::int32_t i) { sum += a[static_cast<std::size_t>(i)]; },
       [&](std::int32_t i) { sum -= a[static_cast<std::size_t>(i)]; },
       [&](std::size_t id) { answers[id] = sum; });
assert(answers[q] == 16);
std::int64_t best = 0, saved = 0;
mo.run_rollback([&](std::int32_t i) { best = std::max(best, a[static_cast<std::size_t>(i)]); },
                [&] { saved = best; }, [&] { best = saved; }, [&] { best = 0; },
                [&](std::size_t id) { answers[id] = best; });
assert(answers[q] == 8);
```

## コールバックの使い方

`run` の開始位置は、最初に処理する区間の左端です。空の集計から始め、添字 `i` を受け取る次の操作を用意します。

- `add_left(i)` と `add_right(i)` で、添字 `i` の要素を区間の左端または右端に追加します。
- `erase_left(i)` と `erase_right(i)` で、添字 `i` の要素を左端または右端から除きます。左右の処理が同じなら、追加と削除をそれぞれ `add(i)` と `erase(i)` にまとめられます。

### 更新版

更新版では最初の `t` 回の変更を反映した状態を時刻 `t` とします。`apply(change_id, left, right)` では指定された変更を適用し、`undo(change_id, left, right)` では取り消します。変更する位置が現在の区間 `[left, right)` に含まれるときは、古い値を集計から除き、新しい値を加えます。区間外なら配列だけを書き換えます。

### 巻き戻し版

`run_rollback` では、照会 $[l,r)$ の左端 $l$ が属するブロックの右境界を $e$ とすると、要素を追加する順序は次のようになります。

- $r\le e$ なら、空の集計を `snapshot()` で保存し、$[l,r)$ の要素を左から順に `add_right(i)` で追加します。`add_left` は呼びません。空区間では `add_right` も呼びません。
- $r>e$ なら、`add_right(i)` で右端を伸ばし、$[e,r)$ の集計を `snapshot()` で保存します。続いて $[l,e)$ の要素を右から順に `add_left(i)` で追加します。

`answer(id)` を呼んだ後、`rollback()` で直近の `snapshot()` の状態に戻します。右境界の先まで集計したブロックを処理し終えたら、`reset()` で集計を空にします。`reset()` はブロックごとに高々 1 回なので、1 回に $O(N)$ 時間かけても合計は $O(NK)$ です。

### 実行後の状態と再実行

`run` の終了後も、配列と集計は戻り値の区間・時刻に対応する状態のままです。再実行の前に集計を空にし、更新版では配列を時刻 0 に戻してください。照会が 0 件ならコールバックを呼ばず、戻り値の各フィールドは 0 になります。

コールバックは左辺値として呼び出せるものを渡してください。受け取った添字や時刻は読み取りにだけ使い、後で必要な値はコピーしてください。ライブラリはコールバックをコピーせず、実行後に保持しません。実行中に本体を変更したり移動したりしないでください。ライブラリが使う作業領域は最初の呼び出しまでに確保します。コールバックが例外を送出しても本体の記録は残りますが、呼び出し側の状態は巻き戻しません。

## ブロック幅の自動選択

自動で選ぶ幅は $1$ 以上 $N$ 以下で、$N=0$ なら $1$ です。以下では $q=\max(1,Q)$ とします。

- 静的版と巻き戻し版では $\lfloor\sqrt{2N^2/q}\rfloor$ を整数演算で求め、幅の範囲に収めます。区間の移動回数は $O(N\sqrt{Q}+Q)$ です。
- 更新版では区間と時刻の移動にかかる費用を $(2/3)qB+N^2/(2B)+UN^2/B^2$ と見積もります。この式の導関数が 0 以上になる条件 $4qB^3\ge 3N^2B+12UN^2$ を満たす最小の幅を倍精度で二分探索します。該当する幅がなければ $N$ を使います。$N,Q,U$ が同程度なら移動回数は $O(N^{5/3})$ です。

区間や時刻の移動 1 回にかかる時間はコールバックによって異なります。自動で選んだ幅が合わないときは、正の `b` を指定して調整できます。

## 型と記録の有効期間

長さ・端点・変更位置・幅の型は `std::int32_t`、照会 ID・変更 ID・時刻の型は `std::size_t` です。端点は `0 <= l <= r <= N` を満たす必要があり、空区間も使えます。記録を消すと対応する ID が無効になります。

コピーは $O(Q+U+1)$ 時間で、コピー後の記録は互いに独立です。代入に失敗しても元の内容は残ります。移動と交換は $O(1)$ 時間です。移動元は長さ 0 になり、再利用できます。自分自身への代入では内容は変わりません。

取得した `std::span` は、記録の追加・消去、容量の変更、代入、所有権の移動のいずれかが成功するまで使えます。領域確保に失敗しても無効にはなりません。

長さや幅が負なら `std::invalid_argument`、区間・時刻・変更位置・ID が範囲外なら `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義するとこれらの入力検査を省きます。容量や自動選択する幅の上限、ゼロ除算を避ける処理は変わりません。

## 検証問題

- 静的版は [Static Range Count Distinct](https://judge.yosupo.jp/problem/static_range_count_distinct) で検証しています。左右の追加・削除を分ける例は [Static Range Inversions Query](https://judge.yosupo.jp/problem/static_range_inversions_query) です。
- 更新版は [Point Set Range Frequency](https://judge.yosupo.jp/problem/point_set_range_frequency)、巻き戻し版は [Static Range Mode Query](https://judge.yosupo.jp/problem/static_range_mode_query) で検証しています。

[アルゴリズム解説](algorithms/mo.md)
