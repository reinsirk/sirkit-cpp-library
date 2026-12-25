# 二項係数（整数・Mint、任意法）

`ModIntBinomial<Mint>` は素数と合成数のどちらの法にも対応します。結果を受け取る `Mint` にはAtCoder Libraryのmodintなどを指定してください。整数を返す `BinomialMod` と共通設定の `BinomialOptions` も同梱しています。

`BinomialMod::index_type` は `std::int64_t`、`BinomialMod::value_type` は `std::uint32_t` です。

計算量のmは法、rは異なる素因子数、Bは全表の総要素数、dはLucasの桁数、sは表外の積の総項数です。表外の積の総項数が `BinomialOptions::max_multiplicative_steps` を超えると `std::length_error` を送出します。

## API

### ModIntBinomial::ModIntBinomial

```text
explicit ModIntBinomial(std::int64_t max_n = 5'000'000, BinomialOptions options = {});
explicit ModIntBinomial(BinomialOptions options);
```

`Mint::mod()` を法として構築し、前計算します。`options` だけを渡した場合は `max_n` に既定値の500万を使います。

**制約** `max_n >= 0`。表の上限は `prepare` と同じです。動的Mintの法は構築前に設定し、変更後は再構築。

**計算量** 構築はO(sqrt(m)+B+r log m)時間・O(B+r)領域。

### ModIntBinomial::prepare

```text
void prepare(std::int64_t max_n = 5'000'000);
```

指定した範囲の計算用表を準備します。

**制約** `max_n >= 0`。法を分解した各素数冪 `q` に対して `min(max_n,q-1)` が `table_limit` 以下であること。

**計算量** O(B+r log m)時間・O(B+r)領域。

### ModIntBinomial::factorial

```text
Mint factorial(std::int64_t n);
```

`n!` を法 `m` で割った余りを返します。`n!` は異なる `n` 個すべてを一列に並べる方法の数です。

**制約** `0! = 1` とします。`n < 0` または `n >= m` なら0を返します。法1では `0!` も0です。

**計算量** 素数法の表内は O(1)。その他は `P(n,n)` と同じです。

### ModIntBinomial::has_inverse_factorial

```text
bool has_inverse_factorial(std::int64_t n) const;
```

`n!` に逆元があるかを判定します。表の大きさや計算回数の上限には依存しません。

**制約** 法 `m > 1` の最小の素因子を `p` とすると、`0 <= n < p` のときだけ `true` を返します。法1では `n >= 0` が条件です。

**計算量** O(1)。

### ModIntBinomial::inverse_factorial

```text
Mint inverse_factorial(std::int64_t n);
```

`n!` を掛けると法 `m` で1になる値を返します。法1では0です。

**制約** `has_inverse_factorial(n)` が `false` なら `std::domain_error` を送出します。

**計算量** 表内は O(1+r)。表の拡張には `prepare` の費用が加わります。表の上限を超えると `factorial(n)` に加えて O(log m) 時間で逆元を求めます。

### ModIntBinomial::P

```text
Mint P(std::int64_t n, std::int64_t k);
```

異なる `n` 個から `k` 個を選んで一列に並べる方法の数 `n! / (n-k)!` を法 `m` で割った余りを返します。`(n-k)!` に逆元がない場合も使えます。

**制約** `n < 0`、`k < 0`、`k > n` のときと法1では0を返します。その他の場合は `k = 0` なら1通りです。

**計算量** 素数法の表内は O(1)。一般には法の素因子 `p` ごとに O(1+log_p(n+1)) 時間です。表を拡張する場合は `prepare` の費用が、上限を超える場合は素因子ごとに高々 `k` 項の積の費用が加わります。

### ModIntBinomial::COM

```text
Mint COM(std::int64_t n, std::int64_t k);
```

二項係数nCkを法の剰余で返します。

**制約** n,kはint64_t。n<0・k<0・k>nは0。動的Mintの法は途中で変更しない。

**計算量** 素数法でn<法かつ準備済みならO(1)。Lucasはd桁と表外の積s項にO(d+s)回のMint演算と高々d回の逆元計算。任意法版は整数版に従う。

### ModIntBinomial::Lucas

```text
Mint Lucas(std::int64_t n, std::int64_t k);
```

素数法でLucasの定理によるnCkを返します。

**制約** 法は素数。検査が有効なとき、合成数や法1を使うと `std::domain_error` を送出します。任意の法で照会するには `COM` を使います。

**計算量** d桁の表内はO(d)。表外は積の総項数sとしてO(d+s)回の係数演算と高々d回の逆元計算。

### ModIntBinomial::H

```text
Mint H(std::int64_t n, std::int64_t k);
```

重複組合せnHkを返します。

**制約** 負のnまたはkでは0。0H0=1、0Hk=0（k>0）。`n+k-1` が `std::int64_t` を超えると `std::overflow_error` を送出します。法1なら0。

**計算量** N=n+k-1としたCOM(N,k)と同じ。素数法でN<法かつ準備済みならO(1)、表外と自動拡張は対応する費用。

### BinomialMod::BinomialMod

```text
explicit BinomialMod(BinomialMod::index_type modulus = 998244353, BinomialMod::index_type max_n = 5'000'000, BinomialOptions options = {});
BinomialMod(BinomialMod::index_type modulus, BinomialOptions options);
```

法と前計算の範囲、上限を指定して構築します。第2引数に `options` を渡した場合は `max_n` に既定値の500万を使います。

**制約** `max_n >= 0`。表の上限は `prepare` と同じです。1<=modulus<=UINT32_MAX。

**計算量** 構築はO(sqrt(m)+B+r log m)時間・O(B+r)領域。

### BinomialMod::mod

```text
BinomialMod::value_type mod() const noexcept;
```

法を返します。

**制約** なし。

**計算量** O(1)。

### BinomialMod::is_prime_modulus

```text
bool is_prime_modulus() const noexcept;
```

法が素数ならtrueを返します。

**制約** なし。

**計算量** O(1)。

### BinomialMod::prepare

```text
void prepare(BinomialMod::index_type max_n = 5'000'000);
```

指定した範囲の計算用表を準備します。

**制約** `max_n >= 0`。法を分解した各素数冪 `q` に対して `min(max_n,q-1)` が `table_limit` 以下であること。

**計算量** O(B+r log m)時間・O(B+r)領域。

### BinomialMod::factorial

```text
BinomialMod::value_type factorial(BinomialMod::index_type n);
```

`n!` を法 `m` で割った余りを返します。`n!` は異なる `n` 個すべてを一列に並べる方法の数です。

**制約** `0! = 1` とします。`n < 0` または `n >= m` なら0を返します。法1では `0!` も0です。

**計算量** 素数法の表内は O(1)。その他は `P(n,n)` と同じです。

### BinomialMod::has_inverse_factorial

```text
bool has_inverse_factorial(BinomialMod::index_type n) const noexcept;
```

`n!` に逆元があるかを判定します。表の大きさや計算回数の上限には依存しません。

**制約** 法 `m > 1` の最小の素因子を `p` とすると、`0 <= n < p` のときだけ `true` を返します。法1では `n >= 0` が条件です。

**計算量** O(1)。

### BinomialMod::inverse_factorial

```text
BinomialMod::value_type inverse_factorial(BinomialMod::index_type n);
```

`n!` を掛けると法 `m` で1になる値を返します。法1では0です。

**制約** `has_inverse_factorial(n)` が `false` なら `std::domain_error` を送出します。

**計算量** 表内は O(1+r)。表の拡張には `prepare` の費用が加わります。表の上限を超えると `factorial(n)` に加えて O(log m) 時間で逆元を求めます。

### BinomialMod::P

```text
BinomialMod::value_type P(BinomialMod::index_type n, BinomialMod::index_type k);
```

異なる `n` 個から `k` 個を選んで一列に並べる方法の数 `n! / (n-k)!` を法 `m` で割った余りを返します。`(n-k)!` に逆元がない場合も使えます。

**制約** `n < 0`、`k < 0`、`k > n` のときと法1では0を返します。その他の場合は `k = 0` なら1通りです。

**計算量** 素数法の表内は O(1)。一般には法の素因子 `p` ごとに O(1+log_p(n+1)) 時間です。表を拡張する場合は `prepare` の費用が、上限を超える場合は素因子ごとに高々 `k` 項の積の費用が加わります。

### BinomialMod::COM

```text
BinomialMod::value_type COM(BinomialMod::index_type n, BinomialMod::index_type k);
```

二項係数nCkを法の剰余で返します。

**制約** n,kはint64_t。n<0・k<0・k>nは0。

**計算量** 素数法でn<法かつ準備済みならO(1)。一般法はO(Σ_p(1+log_p(n+1)))、表外直接積・自動拡張の費用を加える。

### BinomialMod::Lucas

```text
BinomialMod::value_type Lucas(BinomialMod::index_type n, BinomialMod::index_type k);
```

素数法でLucasの定理によるnCkを返します。

**制約** 法は素数。検査が有効なとき、合成数や法1を使うと `std::domain_error` を送出します。任意の法で照会するには `COM` を使います。

**計算量** d桁の表内はO(d)。表外は積の総項数sとしてO(d+s)回の係数演算と高々d回の逆元計算。

### BinomialMod::H

```text
BinomialMod::value_type H(BinomialMod::index_type n, BinomialMod::index_type k);
```

重複組合せnHkを返します。

**制約** 負のnまたはkでは0。0H0=1、0Hk=0（k>0）。`n+k-1` が `std::int64_t` を超えると `std::overflow_error` を送出します。法1なら0。

**計算量** N=n+k-1としたCOM(N,k)と同じ。素数法でN<法かつ準備済みならO(1)、表外と自動拡張は対応する費用。

## 使用例

次の例では利用側で`<atcoder/modint>`を読み込みます。ライブラリ本体にMint実装は含みません。

```cpp
using Mint = atcoder::modint998244353;
sirkit::ModIntBinomial<Mint> comb(100);
const auto ways = comb.COM(10, 3); // ways.val() == 120。
const auto multi = comb.H(3, 4);  // multi.val() == 15。
const auto fact = comb.factorial(5); // fact.val() == 120。
const auto inv = comb.inverse_factorial(5); // (fact * inv).val() == 1。
const auto orders = comb.P(5, 2); // orders.val() == 20。
const bool exists = comb.has_inverse_factorial(Mint::mod()); // false。
sirkit::BinomialMod integer(72, 100);
const auto residue = integer.COM(10, 5); // 36。
```

動的modintの法を変えたら計算器を作り直してください。合成数の法では同梱の整数版を使います。素数専用の `PrimeBinomial` は別のファイルです。

通常のmodintの逆元計算には O(log m) 時間かかります。表を自動拡張する場合は `prepare` の費用が加わります。表を使わずに計算するには `max_n=0` と `table_limit=0` を同時に指定してください。

[完全な使用例](../../Examples/combination_modint_example.cpp)・[方式・表外の計算量・上限の詳細](../binomial_coefficient.md)

[アルゴリズム解説](../algorithms/binomial_coefficient.md)
