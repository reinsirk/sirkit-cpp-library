# 乗法的関数の累積和

`sirkit::MultiplicativePrefixSums` は $f(1)=1$ で、互いに素な $a,b$ に対して $f(ab)=f(a)f(b)$ を満たす関数を扱います。$\sum_{k=1}^N f(k)$ を求めるには、素数での累積和と、素数冪 $p^e$ での値を渡します。

例えば、正の約数の個数は素数で $2$、素数冪で $e+1$ です。素数の個数を $2$ 倍すると、必要な累積和を作れます。

```cpp
const sirkit::MultiplicativePrefixSums sieve(10);
auto primes = sieve.prime_counts();
for (auto &count : primes)
{
    count *= 2;
}
const auto sum = sieve.prefix_sum(primes, [](std::uint64_t, unsigned e)
                                  {
                                      return std::uint64_t{e} + 1;
                                  }); // 27
```

## 構築

```text
explicit MultiplicativePrefixSums(std::uint64_t n)
```

上限 $N$ を `n` に指定します。$1\le i\le N$ に対する異なる商 $\lfloor N/i\rfloor$ を昇順に並べたものが、各表の座標です。$N=10$ のときは `{1, 2, 3, 5, 10}` です。

$N\ge1$ が必要です。構築は $O(\sqrt N\log\log(N+2))$ 時間、$O(\sqrt N)$ 領域です。`std::size_t` が 64 ビット未満で、座標数がその型の最大値以上になると `std::length_error` を投げます。

## `n`

```text
std::uint64_t n() const noexcept
```

構築時の $N$ を $O(1)$ 時間で返します。

## `size`

```text
std::uint64_t size() const noexcept
```

座標数を $O(1)$ 時間で返します。

## `quotient`

```text
std::uint64_t quotient(std::uint64_t index) const
```

添字 `index` の商を $O(1)$ 時間で返します。添字は 0 以上 `size()` 未満です。

## `index_of`

```text
std::optional<std::uint64_t> index_of(std::uint64_t x) const noexcept
```

`quotient(i) == x` となる添字 `i` を $O(1)$ 時間で返します。該当する商がなければ `std::nullopt` です。$N=10$ なら `index_of(5)` の値は `3` で、`index_of(4)` は空です。

## `prime_counts`

```text
std::vector<std::uint64_t> prime_counts() const
```

各商 $v$ について $v$ 以下に素数が何個あるかを求め、座標順に返します。$N=10$ なら `{0, 1, 2, 3, 4}` です。$O(N^{3/4}/\log(N+2))$ 時間、$O(\sqrt N)$ 領域です。

## `prime_prefix_sums`

```text
template <class Weight, class Prefix>
auto prime_prefix_sums(const Weight &weight, const Prefix &prefix) const
```

`weight` には完全乗法的な関数 $w$ を指定します。つまり $w(1)=1$ で、すべての正整数 $a,b$ に対して $w(ab)=w(a)w(b)$ です。`prefix(x)` は $\sum_{k=1}^x w(k)$ を返すようにします。

各商 $v$ までの素数に限った和 $\sum_{p\le v}w(p)$ を座標順に返します。戻り値は `std::vector<T>` で、`T` は `prefix` の戻り値から参照と cv 修飾を除いた型です。`weight` の値は `T` に変換できる必要があります。$O(N^{3/4}/\log(N+2))$ 時間、$O(\sqrt N)$ 領域です。

## `prefix_sum`

```text
template <class T, class PrimePower>
T prefix_sum(const std::vector<T> &prime_sums, const PrimePower &prime_power) const
```

$N$ までの総和を 1 個返します。`prime_sums` の内容は保たれます。入力は[表と値型の条件](#表と値型の条件)のとおりです。$O(N^{3/4}/\log(N+2))$ 時間、$O(\sqrt N)$ 追加領域です。

## `prefix_sums`

```text
template <class T, class PrimePower>
std::vector<T> prefix_sums(std::vector<T> prime_sums, const PrimePower &prime_power) const
```

各商 $v$ までの総和 $\sum_{k=1}^v f(k)$ を座標順に返します。`prime_sums` は値渡しなので、以後使わない表は `std::move` で渡せます。入力は[表と値型の条件](#表と値型の条件)のとおりです。$O(N^{3/4}/\log(N+2))$ 時間、$O(\sqrt N)$ 領域です。

## 表と値型の条件

- `prefix_sum` と `prefix_sums` には同じ形式で入力します。`prime_sums` は `size()` 要素で、各商 $v$ 以下の素数について $\sum_{p\le v}f(p)$ を座標順に入れます。`prime_power(p, e)` は素数 $p$ と正整数 $e$ に対して $f(p^e)$ を `T` で返します。
- `T` は `T{}` を 0、`T{1}` を 1 とする可換環です。`-` と `*` のほか、`prime_prefix_sums` では `-=`、総和の計算では `+=` または `-=` を使います。符号なし整数は型幅で折り返します。符号付き整数では途中の計算も含めて型に収まる必要があります。
- 計算量は `T` の演算とコールバックが各 $O(1)$ の場合です。既定の入力検査では、`n` が 0 のときと `prime_sums` の長さが違うときに `std::invalid_argument`、`quotient` の添字が範囲外のときに `std::out_of_range` を投げます。

[使用例](../Examples/multiplicative_prefix_sums_example.cpp) ／ [Verify](../Verify/current/submissions/sum_of_multiplicative_function.cpp) ／ [Verify Large](../Verify/current/submissions/sum_of_multiplicative_function_large.cpp)

[アルゴリズム解説](algorithms/multiplicative_prefix_sums.md)
