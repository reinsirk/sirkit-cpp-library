# 多分木による点加算と累積和

固定長の整数列に対して、1点への加算と区間和を扱います。木を浅くし、1回の加算で同じノード内の複数の累積和をまとめて更新します。一般の演算を扱う場合は[セグメント木](segment_tree.md)、より少ないメモリで点加算と区間和を扱う場合は [Fenwick Tree](fenwick_tree.md) も参照してください。

## WidePrefixSum<T>

`T` は32ビットまたは64ビットの整数型です。加算と減算はそのビット幅で周回します。添字は0始まりで型は `std::size_t` です。

| 呼び出し | 意味 |
| --- | --- |
| `WidePrefixSum<T>(n)` | 0を n 個並べて構築 |
| `WidePrefixSum<T>(values)` | `std::vector<T>` から構築。元の配列は後で変更してもよい |
| `WidePrefixSum<T>(n, generate)` | `generate(i)` を i = 0, …, n−1 の順にちょうど1回ずつ呼び、その戻り値を初期値にする |
| `prefetch(i)` | 後で使う位置 i の先読みを CPU に依頼。0 ≤ i ≤ n が対象で、それ以外は無視。O(1) 時間 |
| `size()` | 要素数 |
| `add(i, x)` | 位置 i に x を加算。i は n 未満 |
| `prefix(r)` | 先頭から r 個の和 |
| `sum(l, r)` | 半開区間 [l,r) の和。0 ≤ l ≤ r ≤ n |

32ビット整数の列で和を64ビットにしたいときは、`WidePrefixSum<std::int64_t>` のように型を明示します。`std::int64_t` には符号付きと符号なしの32ビット整数、`std::uint64_t` には符号なし32ビット整数の列を渡せます。ベクトルからの構築時に型を省略すると元の要素型を使います。

初期列を保存する必要がなければ `generate` を使います。型 `T` は明示し、戻り値の型はベクトルの要素型と同じ条件にします。n = 0 のときは呼び出しません。途中で例外が出れば呼び出し元にそのまま伝えます。

空区間の和は0です。検査有効時に `add`、`prefix`、`sum` の添字や区間が範囲外なら `std::out_of_range` を送出します。構築の時間と領域は O(n+1)、要素数の取得は O(1)、点加算と照会は O(log(n+1)) 時間です。

## 使用例

```cpp
sirkit::WidePrefixSum sums(std::vector<std::int64_t>{3, 1, 4});
sums.add(1, -2);           // {3, -1, 4}
assert(sums.prefix(2) == 2);
assert(sums.sum(1, 3) == 3);

const std::vector<std::uint32_t> values{3'000'000'000U, 2'000'000'000U};
sirkit::WidePrefixSum<std::int64_t> wide(values);
assert(wide.sum(0, 2) == 5'000'000'000LL);

sirkit::WidePrefixSum<std::int64_t> squares(10, [](std::size_t i)
{
    return static_cast<std::int64_t>(i * i);
});
squares.prefetch(8);
assert(squares.prefix(8) == 140);
```

`prefetch` は今後の操作の位置が分かっているときに使えます。例えばまとめて読み込んだ区間和の数件先の両端を渡せます。結果は変わらず、高速化の効果は CPU や操作列によります。

GCC・Clang で SSE2 または Arm Neon が有効な場合はベクトル型で更新します。実際の命令幅はコンパイラと対象 CPU に依存します。`SIRKIT_DISABLE_SIMD` を定義すると標準 C++ のループを使い、先読みを省きます。

[実行例](../Examples/wide_prefix_sum_example.cpp) · [Verify（Point Add Range Sum）](https://judge.yosupo.jp/problem/point_add_range_sum) · [アルゴリズム解説](algorithms/wide_prefix_sum.md)
