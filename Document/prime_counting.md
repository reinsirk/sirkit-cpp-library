# 素数の個数

整数 `n` 以下の素数の個数を求めます。範囲 `[l, r]` の個数は `r` 以下の個数から `l-1` 以下の個数を引くと求まります。下端が0の場合は引く項を0とします。

## count_primes

```text
std::uint64_t count_primes(std::uint64_t n);
```

上端 `n` を含みます。`n` が0または1なら結果は0です。必要な表がコンテナの容量上限を超えると `std::length_error` を送出します。上限に対して平方根に比例する表を2本確保するので、入力が大きいときは利用できるメモリを確認してください。

1回の実行時間は $O(n^{3/4}+1)$、領域は $O(\sqrt n+1)$ です。範囲の個数を求めるときは上端ごとにふるいを実行します。

## 使用例

```cpp
assert(sirkit::count_primes(1) == 0);
assert(sirkit::count_primes(11) == 5);   // 2, 3, 5, 7, 11
const auto between = sirkit::count_primes(20) - sirkit::count_primes(9);
assert(between == 4);                   // [10, 20] にある 11, 13, 17, 19
```

[使用例](../Examples/prime_counting_example.cpp)・[Verify](../Verify/current/submissions/counting_primes.cpp)

[アルゴリズム解説](algorithms/prime_counting.md)
