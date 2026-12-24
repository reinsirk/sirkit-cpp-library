# 累積和

[Prefix_Sum.cpp](../Algorithm/Prefix_Sum.cpp) には1次元と多次元の累積和が入っています。添字は0始まりで、どの軸も区間の右端を含みません。

- 固定した配列の区間和には `PrefixSum<T>` を使います。`std::vector` を渡すと要素型を推論できます。
- 長方形なら `CumulativeSum2D<T>`、直方体なら `CumulativeSum3D<T>`、一般の $D$ 次元なら `CumulativeSumND<T, D>` です。[多次元累積和](prefix_sum_nd.md)では点に加算して領域の和を求める方法と、領域に加算して点の値を求める方法を選べます。

```cpp
const std::array<std::int64_t, 4> a{3, -1, 4, 2};
const sirkit::PrefixSum<std::int64_t> sums(a);
assert(sums.prefix(2) == 2); // a[0] + a[1]
assert(sums.sum(1, 4) == 5); // a[1] + a[2] + a[3]

sirkit::CumulativeSum2D<int> grid(3, 4);
grid.add(0, 1, 5);
grid.add(2, 3, 7);
grid.build();
assert(grid.query(0, 1, 3, 4) == 12); // 行 [0, 3)、列 [1, 4)
```

## `PrefixSum`

```text
explicit PrefixSum(std::span<const T> values = {});
```

長さ `N` の配列から累積和を作ります。空配列も渡せます。`T{}` は加法の単位元で、累積和と差が `T` に収まることが前提です。時間・領域は `O(N)` です。

## 値を読みながら構築する

```text
template <class ValueAt>
PrefixSum(std::size_t n, ValueAt value_at);
```

元の配列を残す必要がない場合は、要素数 `n` と、添字 `i` を受け取ってその位置の値を返す関数 `value_at` を渡します。次の例では合計の型を明示し、標準入力の整数を順番に読みながら累積和を作ります。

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

[アルゴリズム解説](algorithms/prefix_sum.md)
