# 1点更新・区間出現回数

整数列の値を1つずつ置き換えながら、区間内で指定値が何回出るかを求めます。初期列にない値も代入できます。

`PointSetRangeFrequency` の構築では、`std::vector` をそのまま渡して要素型を推論できます。

要素数を $n$ とし、添字は0から数えます。入力検査が有効な場合、範囲外の添字・区間には `std::out_of_range` を送出します。

## `PointSetRangeFrequency`

```text
template <std::integral T = std::int64_t>
class PointSetRangeFrequency;

explicit PointSetRangeFrequency(std::span<const T> values);
```

整数の初期列を渡します。空の列も扱えます。要素数は $2^{32}-2$ 以下です。 $O(1+n\log(n+1))$ 時間・$O(n+1)$ 領域です。

## `size`

```text
std::size_t size() const noexcept;
```

要素数を返します。 $O(1)$ です。

## `get`

```text
T get(std::size_t i) const;
```

`i < n` の位置の値を返します。 $O(1)$ です。

## `set`

```text
void set(std::size_t i, T value);
```

`i < n` の位置を `value` に置き換えます。 $O(1+\log(n+1))$ です。

## `count`

```text
std::size_t count(std::size_t left, std::size_t right, T value) const;
```

`left <= right <= n` を満たす区間 `[left,right)` で `value` の出現回数を返します。空区間の答えは0です。 $O(1+\log(n+1))$ です。

## 使用例

```cpp
const std::vector<int> values{4, 7, 4, 2};
sirkit::PointSetRangeFrequency<int> frequency(values);
frequency.count(1, 4, 4); // 1
frequency.set(3, 4);
frequency.count(1, 4, 4); // 2
frequency.get(3);        // 4
```

## 操作がすべてそろっている場合

`PointSetRangeFrequencyOperation<T>::set(i, value)` と `count(l, r, value)` で操作を作ります。`point_set_range_frequencies<T>(values, operations)` に初期列と操作列を渡すと、照会の答えだけを元の順に `std::vector<std::uint32_t>` で返します。位置と区間の規則は `PointSetRangeFrequency` と同じです。

```cpp
using Operation = sirkit::PointSetRangeFrequencyOperation<int>;
const std::vector<int> values{4, 7, 4, 2};
const std::vector<Operation> operations{Operation::count(1, 4, 4),
                                        Operation::set(3, 4), Operation::count(1, 4, 4)};
auto counts = sirkit::point_set_range_frequencies<int>(values, operations); // {1, 2}
```

この例では、最初の照会で値が 4 の位置は添字 2 だけです。添字 3 を 4 に変えると、同じ区間で添字 2 と 3 が該当します。元の `values` は変化しません。

操作数を $q$ とし、$n+2q\le 2^{32}-3$ が必要です。ハッシュによる値の分類を含めて期待 $O((n+q+1)\log(n+2))$ 時間、追加領域は $O(n+q+1)$ です。

[使用例](../Examples/point_set_range_frequency_example.cpp) ／ [Verify](../Verify/current/submissions/point_set_range_frequency.cpp) ／ [Library Checker](https://judge.yosupo.jp/problem/point_set_range_frequency)

[アルゴリズム解説](algorithms/point_set_range_frequency.md)
