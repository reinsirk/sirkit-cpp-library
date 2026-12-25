# 二次元 Mo 法

`Mo2D` は固定した二次元配列に対する長方形の質問をまとめて処理します。たとえば「各長方形に何種類の値があるか」を求めるとき、隣り合う質問で重なる部分を数え直さずに済みます。

[1次元の Mo 法](mo.md)も使うなら [Mo.cpp](../Algorithm/Mo.cpp) だけで足ります。長方形の質問だけなら [Mo_2D.cpp](../Algorithm/Mo_2D.cpp) も使えます。

盤面の値と集計は呼び出し側で持ちます。ライブラリに渡すのは、盤面の大きさ、質問の範囲、マスが出入りしたときの処理、答えを保存する処理です。すべての質問が先に分かり、1マスの追加・削除が安いときに向きます。長方形の和だけなら[二次元累積和](prefix_sum_nd.md)の方が簡単です。

## 使い方

次の盤面で左の2列、右下の2マス、空の長方形を順に登録します。

```cpp
const int grid[2][3] = {{1, 2, 1}, {2, 3, 3}};
sirkit::Mo2D mo(2, 3);
mo.add_query(0, 0, 2, 2);
mo.add_query(1, 1, 2, 3);
mo.add_query(0, 1, 0, 3);

int freq[4]{}, distinct = 0;
std::vector<int> result(mo.query_count());
mo.run([&](int i, int j) { if (++freq[grid[i][j]] == 1) ++distinct; },
       [&](int i, int j) { if (--freq[grid[i][j]] == 0) --distinct; },
       [&](std::size_t id) { result[id] = distinct; });
```

値が初めて現れたら種類数を増やし、最後の1個がなくなったら減らします。左の2列には1、2、3があり、右下の2マスは両方とも3です。答えは登録順に `{3, 1, 0}` です。この例では処理順と登録順が異なるので、答えを `result[id]` に保存します。[実行できる例](../Examples/mo_2d_example.cpp)・[order と run の処理順を比べる例](../Examples/mo_example.cpp)

## API

以下では行数を H、列数を W、登録した質問の数を Q とします。

### Mo2D::Mo2D

```text
Mo2D(int rows, int cols);
```

H 行 W 列の盤面用に、質問が空の状態を作ります。盤面のマスを保存する領域は確保しません。

**制約:** 行数と列数はともに非負。負なら検査有効時に `std::invalid_argument`。

**計算量:** O(1) 時間・領域。

### Mo2D::add_query

```text
std::size_t add_query(int top, int left, int bottom, int right);
```

行が `[top,bottom)`、列が `[left,right)` のマスを対象にします。引数は左上の行・列、右下の一つ先の行・列です。戻り値は0始まりの登録番号です。同じ長方形も別の番号で登録できます。

**制約:** `0 <= top <= bottom <= H`、`0 <= left <= right <= W`。高さまたは幅が0でも登録できます。範囲外なら検査有効時に `std::out_of_range`。

**計算量:** 償却 O(1) 時間。全質問で O(Q) 領域。

### Mo2D::run

```text
template<class Add, class Erase, class Answer>
Mo2D::Query run(Add&& add, Erase&& erase, Answer&& answer,
                int row_block = 0, int col_block = 0) const;
```

空の集計から始めます。現在の長方形から出るマスごとに `erase(row,col)`、次に入るマスごとに `add(row,col)` を呼びます。座標は0始まりです。共通部分には触れません。集計が次の長方形と一致すると、空の長方形でも `answer(id)` を1回呼びます。

戻り値は最後に処理した長方形です。外部の集計もその状態で残ります。再実行する前に、上の例なら `freq` と `distinct` を0に戻してください。質問がなければ何も呼ばず、全座標が0の長方形を返します。

**制約:** ブロック幅の条件は `order` と同じです。集計はマスの追加・削除順に依存しないようにします。コールバックから本体を変更しないでください。例外で処理が止まっても、途中の外部集計は巻き戻しません。

**計算量:** `order` に加え、追加と削除を合計 D 回、回答を Q 回行います。各処理が定数時間なら O(1 + Q log(Q+1) + D) 時間、外部集計を除いて O(1+Q) 領域です。両方の幅が自動なら D は O(HW Q^(3/4)) です。

### Mo2D::order

```text
std::vector<std::size_t> order(int row_block = 0, int col_block = 0) const;
```

`run` が質問に答える順に登録番号を返します。各軸で0を指定すると、Q が正ならその軸の長さを Q の4乗根の切り上げで割り、端数を切り上げた幅を使います。最小幅は1です。幅を変えても登録番号は変わりません。

**制約:** 幅は非負。負なら検査有効時に `std::invalid_argument`。

**計算量:** O(1 + Q log(Q+1)) 時間、O(1+Q) 領域。

### Mo2D::query / queries

```text
struct Mo2D::Query { int top, left, bottom, right; };
Mo2D::Query query(std::size_t id) const;
std::span<const Mo2D::Query> queries() const noexcept;
```

`query` は指定した質問のコピーを、`queries` は登録順の一覧を返します。一覧は本体の変更や破棄の後に使わないでください。

**制約:** `id < query_count()`。範囲外なら検査有効時に `std::out_of_range`。

**計算量:** 各 O(1) 時間。

### Mo2D::rows / cols / query_count / empty

```text
int rows() const noexcept;
int cols() const noexcept;
std::size_t query_count() const noexcept;
bool empty() const noexcept;
```

順に行数、列数、登録数、登録数が0かどうかを返します。

**制約:** なし。

**計算量:** 各 O(1) 時間。

### Mo2D::reserve_queries / clear_requests

```text
void reserve_queries(std::size_t n);
void clear_requests() noexcept;
```

`reserve_queries` は n 件分の容量を予約します。`clear_requests` は盤面の大きさを保って質問をすべて消し、次の登録番号を0に戻します。外部の集計は変わりません。

**制約:** 予約する件数は内部の vector の容量上限以下です。`SKIP_RUNTIME_CHECKS` を定義した場合も各操作の入力条件を守ってください。

**計算量:** 予約は再確保時に O(1+Q)、それ以外は O(1) 時間。消去は O(1+Q) 時間。

[ABC278 E の検証コード](../Verify/current/submissions/mo_2d_grid_filling.cpp)では、長方形の外側を数えるため、全マスを集計してから追加と削除の役割を逆にします。

[二次元 Mo 法の仕組みと計算量](algorithms/mo_2d.md)
