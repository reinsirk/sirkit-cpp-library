# 2列の接頭辞に対する Mo 法

[`PrefixPairMo`](../Algorithm/Prefix_Pair_Mo.cpp) は、列 $A$ の先頭 $x$ 個と列 $B$ の先頭 $y$ 個を対象にした照会をまとめて処理します。例えば、両方の接頭辞から値の等しい要素を 1 個ずつ選ぶ方法が何通りあるかを、複数の $(x,y)$ について求められます。

各列の末尾に要素を 1 個加えたり、末尾から 1 個取り除いたりするたびに、集計結果を更新できる場合に使います。列の要素と集計結果は呼び出し側で管理してください。

1 列の区間 $[l,r)$ を動かす場合は [Mo](mo.md)、長方形内の各マスを集計する場合は [Mo2D](mo_2d.md) も参照してください。

## `PrefixPairMo`

```text
PrefixPairMo(int first_size, int second_size);
int first_size() const noexcept;
int second_size() const noexcept;
std::size_t query_count() const noexcept;
bool empty() const noexcept;
```

$A,B$ の長さ $n,m$ を指定します。どちらも 0 以上の整数で、片方または両方が空でも構いません。照会が 0 件の状態で始まります。

- `first_size()` と `second_size()` はそれぞれ $n$ と $m$ を返します。
- `query_count()` は登録した照会の件数 $q$ を返します。`empty()` は $q=0$ のときに `true` を返します。

構築とこれらの操作はそれぞれ $O(1)$ 時間です。

## 照会を登録する

```text
struct Query {
    int first, second;
    bool operator==(const Query&) const = default;
};
std::size_t add_query(int first, int second);
Query query(std::size_t id) const;
std::span<const Query> queries() const noexcept;
void reserve_queries(std::size_t count);
void clear_requests() noexcept;
```

- `add_query(x,y)` は $A[0,x)$ と $B[0,y)$ を対象にします。$0\le x\le n,\ 0\le y\le m$ とします。戻り値は登録順の 0 始まりの ID です。同じ長さの組にも別々の ID を割り当てます。償却 $O(1)$ 時間です。
- `query(id)` は指定した照会の長さの組を `Query{first,second}` として返します。ID は 0 以上 $q$ 未満です。`==` は両方の長さが一致するかを調べます。どちらも $O(1)$ 時間です。
- `queries()` は登録順の全件を指す読み取り専用の `span` を $O(1)$ 時間で返します。再確保や消去の後は `span` を取得し直してください。
- `reserve_queries` は指定件数分の容量を確保します。`clear_requests` は容量を保って照会を消去します。次の ID は 0 です。どちらも $O(q+1)$ 時間以内です。

## 処理順と実行

```text
std::vector<std::size_t> order(int block_size = 0) const;
template <class AddFirst, class EraseFirst, class AddSecond, class EraseSecond, class Answer>
Query run(AddFirst&& add_first, EraseFirst&& erase_first,
          AddSecond&& add_second, EraseSecond&& erase_second,
          Answer&& answer, int block_size = 0) const;
```

`order(b)` は照会を処理する順に ID を並べて返します。`run` にも幅 $b$ を指定すると、この順で照会に答えます。

- 幅を省略するか 0 にすると、照会の分布に応じて処理順を決めます。要素の追加と削除の合計回数が少なくなるように並べ替えます。
- 正の幅 $b$ を指定すると、ブロック番号 $\lfloor x/b\rfloor$ の小さい順に処理します。偶数ブロックでは $y$ の昇順、奇数ブロックでは $y$ の降順です。同じブロックで $y$ も等しい照会は ID の小さい順に処理します。

`run` は両方の接頭辞が空の状態から始めます。照会ごとに、縮める必要がある列から先に要素を削除し、その後で必要な要素を追加します。削除も追加も第 1 列、第 2 列の順です。

| 呼び出し | 集計の変化 |
| --- | --- |
| `add_first(i)`・`erase_first(i)` | $A[i]$ を末尾に加える・末尾から取り除く |
| `add_second(j)`・`erase_second(j)` | $B[j]$ を末尾に加える・末尾から取り除く |
| `answer(id)` | 両方の接頭辞が指定の長さになった時点で、照会 `id` の答えを保存する |

要素番号は 0 始まりの `int`、照会 ID は `std::size_t` です。実行中は照会を変更しないでください。

戻り値は最後に処理した照会の長さの組です。集計結果もこの照会に対応する状態で残ります。もう一度実行するときは、先に集計を空に戻してください。照会が空なら何も呼ばず `{0,0}` を返します。コールバックが例外を投げた場合、集計を巻き戻しません。

### 計算量

`order` は 32 ビットの座標で $O(q+1)$ 時間・領域を使います。`run` はこれに加え、`answer` を $q$ 回呼びます。追加・削除の合計回数は次の通りです。

- 自動の場合は $O(n+m+\sqrt{nmq})$ 回。
- 正の幅 $b$ を指定した場合は $O(n+m+q(b-1)+m\lfloor n/b\rfloor)$ 回。

### 例外

列の長さやブロック幅が負なら `std::invalid_argument`、接頭辞の長さや照会 ID が範囲外なら `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` でこれらの検査を省けます。

## 使用例

各接頭辞から 1 個ずつ選んで積を取り、全ての選び方について足し合わせます。各列の接頭辞の和を `sa` と `sb` に保つと、答えは `sa * sb` です。

```cpp
const int a[]{2, 3}, b[]{4, 5};
sirkit::PrefixPairMo mo(2, 2);
mo.add_query(2, 1);
mo.add_query(1, 2);
std::array<int, 2> result{};
int sa = 0, sb = 0;
mo.run([&](int i) { sa += a[i]; }, [&](int i) { sa -= a[i]; },
       [&](int j) { sb += b[j]; }, [&](int j) { sb -= b[j]; },
       [&](std::size_t id) { result[id] = sa * sb; });
// result は {20, 18}。
```

[値の等しい組を数える例](../Examples/prefix_pair_mo_example.cpp)・[差の絶対値を足す AtCoder Verify](../Verify/current/submissions/prefix_pair_mo.cpp)

[アルゴリズム解説](algorithms/prefix_pair_mo.md)
