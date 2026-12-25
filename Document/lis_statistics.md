# 最長増加部分列の候補・共通要素・個数

[LIS_Statistics.cpp](../Algorithm/LIS_Statistics.cpp) で、どの添字が最長増加部分列（LIS）のどの位置に入るかを調べ、解の個数も計算できます。長さや復元も使う場合は、以下の操作をすべて含む [LIS.cpp](lis.md) を使えます。

```cpp
const std::vector<int> a{1, 4, 3, 2, 5};
const auto [idx, cand] = sirkit::lis_candidates(a);
// idx  = {0, 1, 1, 1, 2}
// cand = {{0}, {1, 2, 3}, {4}}
const auto [length, count] = sirkit::count_lis(a);  // 長さ3、3通り
const auto member = sirkit::lis_membership(a);      // 先頭と末尾が kAll
```

既定は狭義増加です。同じ値を続けて選べる広義増加には各関数に `<false>` を指定します。入力長を $n$、LISの長さを $L$ とし、比較には定数時間かかるとします。

## 位置ごとの候補と共通要素

### lis_candidates

```text
template<bool Strict = true, class T>
LISCandidates lis_candidates(const std::vector<T>& values);
```

`const auto [idx, cand] = sirkit::lis_candidates(values);` と受け取れます。元の列の添字も、LISの中の位置も0始まりです。

- `idx` は `std::vector<std::ptrdiff_t>` です。`idx[i]` は、元の添字 `i` がLISの中で占める位置です。どのLISにも使えないときは `-1` です。
- `cand` は `std::vector<std::vector<std::size_t>>` です。`cand[j]` には、位置 `j` に使える元の添字が昇順に並びます。行数はLISの長さで、空の行はありません。

各行の先頭を順に取ると、添字列が辞書順で最小のLISになります。末尾を取ると最大です。行ごとに自由に選ぶと、増加列にならない場合があります。例えば `{3, 1, 4, 2}` の候補は `{{0, 1}, {2, 3}}` ですが、添字 `0, 3` の値は `3, 2` です。

入力は下記の比較条件を満たす列です。時間は $O(1+n\log(L+1))$、領域は $O(n+1)$ です。

### lis_positions

```text
template<bool Strict = true, class T>
std::vector<std::ptrdiff_t> lis_positions(const std::vector<T>& values);
```

`lis_candidates` と同じ条件で `idx` だけを返します。各添字を使えるか調べるだけなら、`cand` の行を作る費用を省けます。時間は $O(1+n\log(L+1))$、領域は $O(n+1)$ です。

### lis_membership

```text
template<bool Strict = true, class T>
std::vector<LISMembership> lis_membership(const std::vector<T>& values);
```

`lis_candidates` と同じ条件で、添字ごとに `LISMembership` の値を返します。

- `kNone` は、どのLISにも現れない添字です。
- `kSome` は、一部のLISだけに現れる添字です。
- `kAll` は、すべてのLISに共通する添字です。`cand[j]` の候補が1つだけのときに該当します。

時間は $O(1+n\log(L+1))$、領域は $O(n+1)$ です。

## 個数

### count_lis

```text
template<bool Strict = true, class T>
LISCount count_lis(const std::vector<T>& values, std::uint64_t modulus = 1'000'000'007);
```

`LISCount` の `length` は長さ（`std::size_t`）、`count` は選び方の個数を `modulus` で割った余り（`std::uint64_t`）です。値が同じでも添字が違えば区別します。空列では長さ0の解を1通りと数えます。

`values` の条件は `lis_candidates` と同じです。法は正の整数で、素数である必要はありません。`0` を渡すと入力検査の設定にかかわらず `std::invalid_argument` を送出します。時間は $O(1+n\log(L+1))$、領域は $O(n+1)$ です。

## 入力と戻り値

`operator<` は狭義弱順序を満たす必要があります。`==` や `<=` は不要です。標準浮動小数点型の正負の無限大は使えます。NaNを含めると、通常版は `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` ではNaNを含めないでください。

各関数は入力を変更しません。戻り値は元の列を破棄しても使えます。入力が空なら、配列で返す結果もすべて空です。

[完全な使用例](../Examples/lis_statistics_example.cpp)

[アルゴリズム解説](algorithms/lis_statistics.md)
