# 上位・下位K個の和

値を追加・削除しながら、小さい方または大きい方から `k` 個を選び、その和を求めます。同じ値が複数あれば1個ずつ数えます。

- `T` は要素の型、`Sum` は和の型です。どちらにも `bool` を除く整数型を使います。
- `Largest = false` なら小さい順、`Largest = true` なら大きい順に選びます。
- 現在の要素数を `n` とすると、使用領域は `O(n+1)` です。

## TopKSum

```text
template <std::integral T = int, bool Largest = false, std::integral Sum = T>
    requires(!std::same_as<T, bool> && !std::same_as<Sum, bool>)
class TopKSum;

explicit TopKSum(std::size_t k = 0);
TopKSum(const TopKSum &other);
TopKSum(TopKSum &&other);
```

空の多重集合を `O(1)` 時間で作ります。`k` は現在の要素数を超えてもかまいません。

コピーは `O(n+1)` 時間で、以後はそれぞれを独立に更新できます。移動は `O(1)` 時間で、移動元は `k = 0` の空集合になります。

## operator=

```text
TopKSum &operator=(TopKSum other) noexcept;
```

要素と `k` をまとめて代入します。代入先の元の要素数を `m`、代入元の要素数を `n` とすると、コピー代入は `O(m+n+1)` 時間、移動代入は `O(m+1)` 時間です。

## insert

```text
void insert(T value);
```

`value` を1個追加します。`O(log(n+2))` 時間です。

## erase

```text
bool erase(T value);
```

`value` があれば1個削除して `true` を返します。なければ集合を変えずに `false` を返します。`O(log(n+2))` 時間です。

## set_k

```text
void set_k(std::size_t k);
```

選ぶ個数を変更します。変更前後の `min(k,n)` の差の絶対値を `d` とすると、`O(1+d log(n+1))` 時間です。

## sum

```text
Sum sum() const noexcept;
```

指定した順に選んだ `min(k,n)` 個の和を `O(1)` 時間で返します。`k = 0` または空集合なら `0`、`k > n` なら全要素の和です。求める和を `Sum` で表せることが前提です。

## kth

```text
std::optional<T> kth() const noexcept;
```

指定した順序で `k` 番目の値を返します。`k = 0` または `k > n` なら `std::nullopt` です。`O(1)` 時間です。

## k

```text
std::size_t k() const noexcept;
```

指定した `k` をそのまま返します。`O(1)` 時間です。

## size

```text
std::size_t size() const noexcept;
```

重複を含む全要素数を返します。`O(1)` 時間です。

## empty

```text
bool empty() const noexcept;
```

要素が1個もなければ `true` を返します。`O(1)` 時間です。

## clear

```text
void clear() noexcept;
```

`k` を保ったまま全要素を削除します。`O(n+1)` 時間です。

## swap

```text
void swap(TopKSum &other) noexcept;
```

この集合と `other` の間で、全要素と `k` を交換します。`O(1)` 時間です。

## 使用例

```cpp
sirkit::TopKSum<int, true, std::int64_t> largest(2);
for (int value : {3, 7, 5, 7})
{
    largest.insert(value);
}
assert(largest.sum() == 14);
largest.erase(7);
assert(largest.sum() == 12);
```

[完全な使用例](../Examples/top_k_sum_example.cpp)

[アルゴリズム解説](algorithms/top_k_sum.md)
