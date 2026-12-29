# 点更新付き区間LIS（長さに上限を指定）

整数列の値を1つずつ変えながら、指定した区間に長さ $k$ の増加部分列があるかを調べられます。あらかじめ上限を $k$ に設定すると、答えが $k$ 未満のときは実際の最長増加部分列（LIS）の長さが分かります。

```cpp
const std::vector a{1, 2, 2, 3, 5};
sirkit::CappedRangeLIS seq(a, 3);
auto x = seq.length();     // 3。1, 2, 3, 5 の長さは4だが、上限は3
auto y = seq.length(1, 4); // 2。2, 2, 3 から 2, 3 を選ぶ
seq.set(2, 1);             // 1, 2, 1, 3, 5
seq.set(1, 1);             // 1, 1, 1, 3, 5
auto z = seq.length(0, 3); // 1
```

## 初期列と上限を指定する

```text
template <std::integral T, bool Strict = true>
    requires (!std::same_as<T, bool> && std::same_as<T, std::remove_cv_t<T>> && sizeof(T) <= 8)
class CappedRangeLIS;

explicit CappedRangeLIS(std::span<const T> values, int limit);
```

`values` をコピーします。`T` は `bool` を除く64ビット以下の整数型です。`std::vector<T>` からは `T` を推論できます。既定では狭義増加を求めます。`CappedRangeLIS<int, false>` のように `Strict` を `false` にすると同じ値を続けて選べるため、上の例の初期列の区間 `[1, 4)` では答えが3になります。

列の長さを $n$ とします。空列も指定できます。$n$ が `INT_MAX / 4` を超えると `std::length_error` を送出します。`limit` は正の整数です。通常版では0以下なら `std::invalid_argument` を送出します。

構築とコピーにはそれぞれ $O(1+n\log^2(n+2))$ 時間、$O(1+n\log(n+2))$ 領域を使います。コピーした列は独立です。移動元は上限0の空列になります。

## 区間または列全体の長さを調べる

```text
int length(int left, int right) const;
int length() const noexcept;
```

`length(left, right)` は0始まりの半開区間 `[left, right)` で、LISの長さと `limit()` の小さい方を $O(\log^2(n+2))$ 時間で返します。空区間では0です。`0 <= left <= right <= size()` を満たしてください。通常版では範囲外なら `std::out_of_range` を送出します。

`length()` は列全体について同じ答えを $O(1)$ 時間で返します。

## 値を1つ変更する

```text
void set(int i, T value);
```

0始まりの位置 `i` の値を `value` に置き換えます。`0 <= i < size()` が必要です。通常版では範囲外なら `std::out_of_range` を送出し、元の列を保ちます。更新中にメモリ確保に失敗すると、上限0の空列にして例外を再送出します。

$t=\min(n,\mathrm{limit})$ として、1回あたり償却 $O((t+1)\log^3(n+2))$ 時間です。更新を重ねて木が偏ると、1回の更新で根から木全体を作り直すこともあります。同じ値への更新は $O(1)$ 時間です。

## 要素数と上限を調べる

```text
int size() const noexcept;
bool empty() const noexcept;
int limit() const noexcept;
```

順に、列の要素数、空列かどうか、構築時に指定した上限を返します。上限が要素数より大きくても `limit()` は指定した値を返します。いずれも $O(1)$ 時間です。

## 現在の値を読む

```text
T get(int i) const;
std::span<const T> values() const noexcept;
```

`get(i)` は位置 `i` の値を返します。添字の条件と範囲外の扱いは `set` と同じです。`values()` は列全体を読み取り専用で参照します。いずれも $O(1)$ 時間です。参照にはその後の `set` の結果も反映されます。列の破棄や代入、更新中のメモリ確保の失敗で、参照先を失うことがあります。

## 上限の決め方

複数の長さについて判定するなら、知りたい最大の長さを上限にします。上限を $n$ にすると常に正確な長さを返せますが、更新時間の上界も大きくなります。短い区間をたまに調べる場合や、毎回すぐに上限に届く場合は、[通常のLIS](lis.md) の手順で区間を先頭から調べ、上限に達した時点で打ち切る方法も有効です。

列を変更しない場合は同梱の [StaticRangeLIS](static_range_lis.md)、要素を挿入・削除して列全体の長さを求める場合は [DynamicLIS](dynamic_lis.md) を使えます。

## メモリ使用量の目安

長さ 100 万の `std::int64_t` の昇順列に対し、上限を 16 にすると約 382 MiB、列の長さにすると約 484 MiB を使いました。長さ 1,048,577 の列で上限を列の長さにすると約 549 MiB になり、512 MiB を超えます。

Linux x86-64 と GCC 15.2 の通常版で、構築後に 6 回更新したときのプロセスの最大常駐メモリ（5 回の中央値）です。入力と検算に使う長さ $n$ の配列 2 本も含みます。実際の使用量は列の内容や更新の仕方でも変わります。

[使用例](../Examples/capped_range_lis_example.cpp) ／ [点更新と区間照会のローカル検証](../Verify/current/submissions/capped_range_lis.cpp) ／ [愚直解との比較](../Verify/current/tests/capped_range_lis_reference_test.cpp)

[アルゴリズム解説](algorithms/capped_range_lis.md)
