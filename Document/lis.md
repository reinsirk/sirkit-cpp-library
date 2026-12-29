# 最長増加部分列

列から添字の順を保って要素を選び、値が増加する最長の部分列（LIS）を求めます。[Algorithm/LIS.cpp](../Algorithm/LIS.cpp) だけで、長さ、復元した列、選び方の個数、各位置の候補を取得できます。

既定の狭義増加では同じ値を続けて選べません。`<false>` を付けると同じ値も許す広義増加になります。接頭辞を扱う `LIS` だけは `<true>` または `<false>` の指定が必要です。

```cpp
const std::vector<int> a{2, 1, 4, 5, 3};
const auto [idx, cand] = sirkit::lis_candidates(a);
// idx  = {0, 0, 1, 2, -1}
// cand = {{0, 1}, {2}, {3}}
const auto [length, count] = sirkit::count_lis(a);  // 長さ3、2通り
const auto indices = sirkit::LISIndices(a);         // {0, 2, 3} または {1, 2, 3}
```

先頭に `2` と `1` のどちらを選んでも、その後は `4, 5` と続きます。末尾の `3` を使うと長さ3には届きません。

## 用途に合わせて選ぶ

- 列の途中で挿入・削除・置換を繰り返し、毎回列全体のLIS長を求める場合は、[動的LIS](dynamic_lis.md) を使います。
- 1要素ずつ値を変えながら、指定した区間に長さ $k$ の狭義増加部分列や非減少部分列があるか調べるには、[上限付き区間LIS](capped_range_lis.md) を使います。
- 部分区間ごとに長さを求める場合は、[固定した列の狭義LIS](static_range_lis.md) または [一点更新ができる小さい値域の広義LIS](range_nondecreasing_subsequence.md) を使います。
- その区間からさらに値の下限・上限で絞り込む場合は、[添字と値の範囲を指定する区間LIS](rectangle_lis.md) に問いをまとめて渡します。
- [各要素の値を区間から選ぶ](interval_lis.md) 場合と、[末尾への追加を巻き戻す](rollback_lis.md) 場合にも専用の実装があります。
- [増加してから減少する列](longest_bitonic_subsequence.md) や [順序を保つ重み付きマッチング](weighted_monotone_matching.md) も扱えます。
- 個数・所属・候補だけなら [LIS_Statistics.cpp](lis_statistics.md) も単独で使えます。

## 長さ

入力長を $n$、LISの長さを $L$ とします。比較や要素のコピーは1回あたり定数時間とします。

### LISLength

```text
template<bool Strict = true, class T>
std::size_t LISLength(const std::vector<T>& v);
```

列全体のLISの長さを返します。空列なら0です。`T` には比較、コピー構築、代入を使います。時間は $O(1+n\log(L+1))$、追加領域は $O(L+1)$ です。

### LIS

```text
template<bool Strict, class T>
std::vector<std::size_t> LIS(const std::vector<T>& v);
```

入力の先頭から `v[i]` までのLISの長さを、結果の `i` 番目に格納します。`v[i]` は選ばなくても構いません。`Strict` を明示し、`T` には `LISLength` と同じ条件の型を使います。時間は $O(1+n\log(L+1))$、領域は $O(n+1)$ です。

### LISEndingLengths

```text
template<bool Strict = true, class T>
std::vector<std::size_t> LISEndingLengths(const std::vector<T>& v);
```

各 `v[i]` を必ず末尾に使う増加部分列の最大の長さを返します。`T` の条件は `LISLength` と同じです。時間は $O(1+n\log(L+1))$、領域は $O(n+1)$ です。

```cpp
const std::vector<int> v{3, 1, 2, 0};
const auto prefix = sirkit::LIS<true>(v);         // {1, 1, 2, 2}
const auto ending = sirkit::LISEndingLengths(v);  // {1, 1, 2, 1}
```

## 復元

### LISIndices

```text
template<bool Strict = true, class T>
std::vector<std::size_t> LISIndices(const std::vector<T>& v);
```

LISを1つ選び、元の列の添字を昇順で返します。複数の解があるときの選び方は任意です。比較できる型なら、コピー構築や既定構築ができなくても使えます。時間は $O(1+n\log(L+1))$、領域は $O(n+1)$ です。

### LISSequence

```text
template<bool Strict = true, class T>
std::vector<T> LISSequence(const std::vector<T>& v);
```

LISを1つ選び、値をコピーして返します。`T` は比較とコピー構築ができる型です。時間は $O(1+n\log(L+1))$、領域は $O(n+1)$ です。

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

`operator<` は狭義弱順序を満たす必要があります。`==` や `<=` は不要です。長さの計算と値の復元には、各節に記したコピー操作も必要です。標準浮動小数点型の正負の無限大は使えます。NaNを含めると、通常版は `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` ではNaNを含めないでください。

各関数は入力を変更しません。戻り値は元の列を破棄しても使えます。入力が空なら、配列で返す結果もすべて空です。

[完全な使用例](../Examples/lis_example.cpp)

[長さと復元の解説](algorithms/lis.md)・[候補と個数の解説](algorithms/lis_statistics.md)
