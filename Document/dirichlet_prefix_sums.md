# Dirichlet積と累積和

$N$ を正整数で割って得られる商の位置だけで、数列の累積和を扱います。同じ位置で Dirichlet 積、商、逆元の累積和を求められます。

例えば $N=10$ の座標は $1,2,3,5,10$ です。すべての項が 1 の列は、各座標までの和を並べた `{1, 2, 3, 5, 10}` で渡します。この列どうしを掛けると約数の個数の累積和 `{1, 3, 5, 10, 27}` が得られます。

## 構築

```text
template <class T>
explicit DirichletPrefixSums(std::uint64_t n)

template <std::uint32_t Mod = 998244353>
explicit DirichletPrefixSumsMod(std::uint64_t n)
```

正整数 $N$ を `n` に渡します。どちらも構築は $O(\log\log(N+2))$ 時間、$O(1)$ 領域です。

- `DirichletPrefixSums<T>` は可換環を使います。`T{}` が 0、`T{1}` が 1 で、加減算・乗算、`+=` と等値比較ができる型を指定します。符号付き整数では、返す累積和がすべて型に収まるときに整数として正確です。符号なし整数ではその型のビット幅で折り返します。
- `DirichletPrefixSumsMod<Mod>` は $2\le\mathrm{Mod}\le 2^{30}$ の剰余で計算します。以下の `T` は `std::uint32_t` です。入力をすべて 0 以上 `Mod` 未満にしてください。合成数の法も使えます。

## `n`

```text
std::uint64_t n() const noexcept
```

構築時の $N$ を返します。$O(1)$ 時間です。

## `size`

```text
std::uint64_t size() const noexcept
```

$1\le i\le N$ に対する異なる $\lfloor N/i\rfloor$ の個数を返します。$O(1)$ 時間です。

## `quotient`

```text
std::uint64_t quotient(std::uint64_t index) const
```

商を昇順に並べたときの位置 `index` の値を返します。添字は 0 始まりで、`size()` 未満です。$O(1)$ 時間です。

## `index_of`

```text
std::optional<std::uint64_t> index_of(std::uint64_t x) const noexcept
```

`quotient(i) == x` を満たす添字 `i` を返します。該当する商がなければ `std::nullopt` です。$O(1)$ 時間です。

## `convolution`

```text
std::vector<T> convolution(std::span<const T> left, std::span<const T> right) const
```

`left` と `right` に $f,g$ の累積和を渡します。Dirichlet 積 $(f*g)(k)=\sum_{ij=k}f(i)g(j)$ の累積和を返します。入出力はどれも `quotient` の順に `size()` 要素です。$O(N^{2/3})$ 回の環演算と $O(\sqrt N)$ の追加領域を使います。

## `divide`

```text
std::vector<T> divide(std::span<const T> product, std::span<const T> divisor, T inverse_at_one) const
std::vector<T> divide(std::span<const T> product, std::span<const T> divisor) const  // Mod版のみ
```

`product` に $h$、`divisor` に $f$ の累積和を渡すと、$f*g=h$ を満たす $g$ の累積和を返します。入出力の並べ方は `convolution` と同じです。

`inverse_at_one` には `divisor[0]` の乗法逆元を指定します。符号付き整数では初項が $1$ または $-1$ の場合に使えます。Mod版で省略すると初項の逆元を求め、存在しなければ `std::domain_error` を送出します。$O(N^{2/3})$ 回の環演算と $O(\sqrt N)$ の追加領域を使い、省略時はさらに $O(\log \mathrm{Mod})$ 時間かかります。

## `inverse`

```text
std::vector<T> inverse(std::span<const T> divisor, T inverse_at_one) const
std::vector<T> inverse(std::span<const T> divisor) const  // Mod版のみ
```

`divisor` に $f$ の累積和を渡すと、Dirichlet 積の逆元の累積和を返します。`divide` の `product` を全座標で 1 にした操作です。初項の逆元の指定方法と例外は `divide` と同じです。$O(N^{2/3})$ 回の環演算と $O(\sqrt N)$ の追加領域を使い、逆元の指定を省くとさらに $O(\log \mathrm{Mod})$ 時間かかります。

```cpp
const sirkit::DirichletPrefixSumsMod<12> layout(10);
const std::vector<std::uint32_t> ones{1, 2, 3, 5, 10};
const auto divisors = layout.convolution(ones, ones);
const auto sum = divisors[layout.index_of(5).value()]; // 10
const auto recovered = layout.divide(divisors, ones);   // ones に戻る
const auto mobius = layout.inverse(ones);                // 最後は -1 を 12 で割った余りの 11
```

[整数と剰余での使用例](../Examples/dirichlet_prefix_sums_example.cpp) ／ [積のVerify](../Verify/current/submissions/dirichlet_convolution_and_prefix_sums.cpp) ／ [逆元のVerify](../Verify/current/submissions/dirichlet_inverse_and_prefix_sums.cpp)

[アルゴリズム解説](algorithms/dirichlet_prefix_sums.md)
