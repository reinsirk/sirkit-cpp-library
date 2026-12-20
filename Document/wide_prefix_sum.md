# 多分木による点加算と累積和

固定長の整数列に対して、1点への加算と区間和を扱います。木を浅くし、1回の加算で同じノード内の複数の累積和をまとめて更新します。一般の演算を扱う場合は[セグメント木](segment_tree.md)、より少ないメモリで点加算と区間和を扱う場合は [Fenwick Tree](fenwick_tree.md) も参照してください。

## WidePrefixSum<T>

`T` は32ビットまたは64ビットの整数型です。加算と減算はそのビット幅で周回します。添字は0始まりで型は `std::size_t` です。

| 呼び出し | 意味 |
| --- | --- |
| `WidePrefixSum<T>(n)` | 0を n 個並べて構築 |
| `WidePrefixSum<T>(values)` | `std::vector<T>` から構築。元の配列は後で変更してもよい |
| `size()` | 要素数 |
| `add(i, x)` | 位置 i に x を加算。i は n 未満 |
| `prefix(r)` | 先頭から r 個の和 |
| `sum(l, r)` | 半開区間 [l,r) の和。0 ≤ l ≤ r ≤ n |

空区間の和は0です。検査有効時に添字や区間が範囲外なら `std::out_of_range` を送出します。構築の時間と領域は O(n+1)、要素数の取得は O(1)、点加算と照会は O(log(n+1)) 時間です。

## 使用例

```cpp
sirkit::WidePrefixSum sums(std::vector<std::int64_t>{3, 1, 4});
sums.add(1, -2);           // {3, -1, 4}
assert(sums.prefix(2) == 2);
assert(sums.sum(1, 3) == 3);
```

GCC・Clang で SSE2 または Arm Neon が有効な場合はベクトル型で更新します。実際の命令幅はコンパイラと対象 CPU に依存します。`SIRKIT_DISABLE_SIMD` を定義すると標準 C++ のループを使います。

[実行例](../Examples/wide_prefix_sum_example.cpp) · [Verify（Point Add Range Sum）](https://judge.yosupo.jp/problem/point_add_range_sum) · [アルゴリズム解説](algorithms/wide_prefix_sum.md)
