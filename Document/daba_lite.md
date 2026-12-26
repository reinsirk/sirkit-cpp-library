# 最悪定数時間でキュー全体を集約する

[DataStructure/DABA_Lite.cpp](../DataStructure/DABA_Lite.cpp) は容量を先に決めて使うキューです。末尾への追加と先頭の削除を繰り返しながら、全要素を先頭から順に結合した値を取得できます。大量の追加の直後でも、先頭の削除に必要な結合は最大 2 回です。個々の値を読みたい場合や容量を決められない場合は [2 スタックの SWAG](sliding_window_aggregation.md) を使います。

```cpp
sirkit::DabaLite q(3, 0, std::plus<int>{});
q.push_back(7);
q.push_back(2);
int total = q.all_prod();  // 9
q.pop_front();
int rest = q.all_prod();   // 2
```

[直近 3 個の最小値を求める例](../Examples/daba_lite_example.cpp)・[一次関数を合成する Verify](../Verify/current/drivers/daba_lite_main.cpp)

## 構築

```text
template <class T, class Op>
explicit DabaLite(std::size_t capacity, const T &identity, Op op = Op{});
```

同時に保持する個数の上限を `capacity`、左右の単位元を `identity` とします。容量 0 のキューは常に空で満杯です。和なら 0、積なら 1 が単位元です。

`op(a,b)` には左から順に結合する演算を渡します。結合法則を満たし、引数を変更せずに `const` で呼び出せることが必要です。交換法則や逆演算は不要です。`T` と `Op` はコピー可能で、`T` のムーブ代入は例外を投げないものとします。

値と演算子のコピー、代入、破棄、結合を定数時間とします。容量を $C$ とすると構築は $O(C+1)$ 時間・領域です。構築後はキューの配列を再確保しません。

## 追加と削除

```text
void push_back(const T &value);
void pop_front();
```

`push_back` は末尾に値を 1 つコピーします。`pop_front` は先頭を 1 つ削除します。満杯のときの追加と空のときの削除はできません。検査有効時はそれぞれ `std::length_error` と `std::out_of_range` を投げます。コピーや結合が例外を投げてもキューの列は変わりません。

追加は最大 3 回、削除は最大 2 回の結合で、各操作は最悪 $O(1)$ 時間です。

## 全体の集約

```text
T all_prod() const;
```

先頭から順に結合した値を返します。空なら単位元を返します。結合は最大 1 回で、最悪 $O(1)$ 時間です。

## 個数と容量

```text
std::size_t size() const noexcept;
std::size_t capacity() const noexcept;
bool empty() const noexcept;
bool full() const noexcept;
void clear() noexcept;
```

順に現在の個数、容量、空かどうか、満杯かどうかを返します。`clear` は容量を保ったままキューを空にします。削除済みの値や中間結果が使っていた領域は上書きや破棄まで残ることがあります。いずれも最悪 $O(1)$ 時間です。

## コピーと移動

```text
DabaLite(const DabaLite &other);
DabaLite(DabaLite &&other) noexcept(std::is_nothrow_copy_constructible_v<Op> && std::is_nothrow_copy_constructible_v<T>);
DabaLite &operator=(DabaLite other) noexcept;
```

コピーは独立し、移動元は容量 0 の空キューになります。内部で積を別のマスに移した後も、移動元の `T` をコピー・代入できる必要があります。コピー構築は $O(C+1)$ 時間・領域、移動構築は $O(1)$ 時間・追加領域です。代入には `T` と `Op` の例外を投げない交換が必要です。引数の構築に加えて、元の容量を $D$ とすると古い配列の破棄に $O(D+1)$ 時間かかります。

[削除の前に積を少しずつ準備する仕組み](algorithms/daba_lite.md)
