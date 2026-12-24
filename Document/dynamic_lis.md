# 挿入・削除・置換ができる最長増加部分列

整数列を編集するたびに、列全体の狭義最長増加部分列（LIS）の長さを取得できます。要素は元の順に飛び飛びに選べますが、同じ値を2回選ぶことはできません。

```cpp
sirkit::DynamicLIS seq(std::vector{3, 1, 4, 4}, 5);
auto a = seq.length();  // 2。例えば 1, 4
seq.insert(2, 2);       // 3, 1, 2, 4, 4
auto b = seq.length();  // 3。1, 2, 4
seq.set(4, 5);          // 3, 1, 2, 4, 5
auto c = seq.length();  // 4
seq.erase(1);           // 3, 2, 4, 5
auto d = seq.length();  // 3
```

編集が少ない場合や、実際の部分列を復元したい場合は [通常のLIS](lis.md) が手軽です。列を固定して区間ごとの長さを調べる場合は、同梱の [`StaticRangeLIS` と `static_range_lis_lengths`](static_range_lis.md) を使えます。

## 初期列と長さの上限を決める

```text
template <std::integral T = std::int64_t>
    requires (std::same_as<T, std::remove_cv_t<T>> && !std::same_as<T, bool> &&
              sizeof(T) <= sizeof(std::uint64_t))
class DynamicLIS;

explicit DynamicLIS<T>(std::size_t capacity);
explicit DynamicLIS<T>(std::span<const T> initial);
DynamicLIS<T>(std::span<const T> initial, std::size_t capacity);
```

`T` は `bool` を除く64ビット以下の整数型です。負の値や型の最小値・最大値も使えます。空列から始めるときは、保持する要素数の上限 `capacity` だけを渡します。

`initial` を渡すと要素をコピーします。`std::vector<T>` からは `T` を推論できます。初期列だけを渡した場合は初期長が上限です。要素を1つ削除すれば、1つ挿入できます。上の例では4要素から5要素に増えるので、上限に5を指定しています。

初期長以上、`INT_MAX / 4` 以下の上限 $C$ を指定してください。範囲外なら `std::length_error` を送出します。上限が大きいほど更新のために扱うブロックも大きくなるため、操作中の最大長に近い値を選びます。

構築時間と領域はともに $O((C+1)\log^2(C+2))$ 以内です。コピーは独立で、構築と同じ計算量です。移動元は上限0の空列になります。

## LISの長さを調べる

```text
std::size_t length() const noexcept;
```

現在の列から選べる狭義増加部分列の最大の長さを $O(1)$ 時間で返します。空列なら0です。

## 列に含まれる要素数と上限を調べる

```text
std::size_t size() const noexcept;
bool empty() const noexcept;
std::size_t capacity() const noexcept;
```

`size()` は列全体の要素数、`empty()` は列が空かどうか、`capacity()` は構築時に決めた上限を返します。いずれも $O(1)$ 時間です。

## 挿入・削除・置換する

```text
void insert(std::size_t i, T x);
void erase(std::size_t i);
void set(std::size_t i, T x);
```

添字は毎回、編集直前の列の先頭を0として数えます。

- `insert(i, x)` は位置 `i` の直前に `x` を入れます。`i == size()` なら末尾に追加します。上限に達していると `std::length_error` を送出します。
- `erase(i)` は位置 `i` を削除します。後続の位置は1つずつ小さくなります。
- `set(i, x)` は位置 `i` の値を `x` に置き換えます。

`insert` は `i <= size()`、ほかの2操作は `i < size()` が必要です。通常版では範囲外の添字に `std::out_of_range` を送出します。各操作は最悪 $O(\sqrt{C+1}\log^2(C+2))$ 時間です。

添字や長さの検査で例外が出た場合、元の列に変更はありません。編集途中にメモリ確保に失敗した場合や、内部で片方の領域の節点数が $2^{31}-2$ を超える場合は上限0の空列になります。後者では `std::length_error` を送出します。

## 編集後の値を読む

```text
T get(std::size_t i) const;
std::vector<T> values() const;
```

`get(i)` は0始まりの位置 `i` の値を $O(\sqrt{C+1})$ 時間で返します。`i < size()` が必要で、通常版では範囲外なら `std::out_of_range` を送出します。

`values()` は現在の列を順にコピーして返します。要素数を $n$ とすると $O(n+\sqrt{C+1})$ 時間、戻り値に $O(n+1)$ 領域を使います。

[使用例](../Examples/dynamic_lis_example.cpp) ／ [編集列によるローカル検証](../Verify/current/submissions/dynamic_lis_edits.cpp) ／ [二乗DPとの比較](../Verify/current/tests/dynamic_lis_reference_test.cpp)

[アルゴリズム解説](algorithms/dynamic_lis.md)
