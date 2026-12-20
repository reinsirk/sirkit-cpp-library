# 累積和

`sirkit::PrefixSum<T>` は固定した1次元配列の区間和を繰り返し求めるときに使います。添字は0始まりで、区間の右端は含みません。

`PrefixSum` の構築では、`std::vector` をそのまま渡して要素型を推論できます。

```cpp
const std::array<std::int64_t, 4> a{3, -1, 4, 2};
const sirkit::PrefixSum<std::int64_t> sums(a);
assert(sums.prefix(2) == 2); // a[0] + a[1]
assert(sums.sum(1, 4) == 5); // a[1] + a[2] + a[3]
```

## `PrefixSum`

```text
explicit PrefixSum(std::span<const T> values = {});
```

長さ `N` の配列から累積和を作ります。空配列も渡せます。`T{}` は加法の単位元で、累積和と差が `T` に収まることが前提です。時間・領域は `O(N)` です。

## 値を読みながら構築する

```cpp
template <class ValueAt>
PrefixSum(std::size_t n, ValueAt value_at);
```

元の配列を残す必要がない場合は、要素数 `n` と、添字 `i` を受け取ってその位置の値を返す関数 `value_at` を渡します。次の例では、標準入力の整数を順番に読みながら累積和を作ります。合計の型は明示します。

```cpp
std::size_t n;
std::cin >> n;
const sirkit::PrefixSum<std::int64_t> sums(n, [](std::size_t) {
    std::int64_t x;
    std::cin >> x;
    return x;
});
std::cout << sums.sum(0, n) << '\n';
```

`value_at(i)` は `i = 0, 1, …, n-1` の順に各1回呼ばれます。`n = 0` なら呼びません。戻り値は `T` の累積和に加算できる型にします。関数は構築後に保持しません。呼び出しと加算が定数時間なら構築時間は $O(n+1)$、累積和の保存領域は $O(n+1)$ です。先頭のゼロを含めて `n+1` 個の要素が `std::vector<T>::max_size()` を超える場合は `std::length_error` を送出します。

## `prefix`

```text
T prefix(std::size_t right) const;
```

先頭から `right` 個の和を返します。`right` は `0` 以上 `size()` 以下で、`prefix(0)` は `T{}` を返します。時間は `O(1)` です。

## `sum`

```text
T sum(std::size_t left, std::size_t right) const;
```

半開区間 `[left, right)` の和を返します。`0 <= left <= right <= size()` を満たす端点を渡します。空区間の和は `T{}` で、時間は `O(1)` です。

## `size`

```text
std::size_t size() const noexcept;
```

元の配列の要素数を返します。時間は `O(1)` です。

`prefix` と `sum` の範囲外指定は `std::out_of_range` になります。`SKIP_RUNTIME_CHECKS` を定義する場合は有効な範囲を渡します。

[使用例](../Examples/prefix_sum_example.cpp) · [Verifyコード](../Verify/current/submissions/prefix_sum.cpp) · [Static Range Sum](https://judge.yosupo.jp/problem/static_range_sum)

長方形や直方体の和には[多次元累積和](prefix_sum_nd.md)を使えます。

[アルゴリズム解説](algorithms/prefix_sum.md)
