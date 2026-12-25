# 二項係数（整数・任意法）

`BinomialMod`は、法`1..UINT32_MAX`の二項係数を整数で返します。合成数の法にも対応し、Mint実装を用意する必要はありません。`n,k`は`std::int64_t`です。

`BinomialMod::index_type` は `std::int64_t`、`BinomialMod::value_type` は `std::uint32_t` です。

計算量のmは法、rは異なる素因子数、Bは全表の総要素数、dはLucasの桁数、sは表外の積の総項数です。表外の積の総項数が `BinomialOptions::max_multiplicative_steps` を超えると `std::length_error` を送出します。

## API

### BinomialMod::BinomialMod

```text
explicit BinomialMod(BinomialMod::index_type modulus = 998244353, BinomialMod::index_type max_n = 5'000'000, BinomialOptions options = {});
BinomialMod(BinomialMod::index_type modulus, BinomialOptions options);
```

使う法、前計算の範囲と上限を指定して構築します。第2引数に `options` を渡した場合は `max_n` に既定値の500万を使います。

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

```cpp
sirkit::BinomialMod comb(72, 100);
const auto ways = comb.COM(10, 5); // 252 mod 72 = 36。
const auto multi = comb.H(3, 2);   // 6。
const auto modulus = comb.mod();  // 72。
const auto fact = comb.factorial(3); // 6。
const bool exists = comb.has_inverse_factorial(3); // false。6と72は公約数を持つ。
const auto orders = comb.P(5, 2); // 5×4 = 20。
sirkit::BinomialMod odd(35, 4);
const auto inv = odd.inverse_factorial(4); // 19。24×19を35で割ると1余る。
```

`BinomialOptions.table_limit`は各表の最大添字、`max_multiplicative_steps`は1照会の積の回数上限です。表を持たない場合は構築時の`max_n=0`に加えて`table_limit=0`も指定します。計算予算・容量保護・数学的な0判定は`SKIP_RUNTIME_CHECKS`でも維持します。

[完全な使用例](../../Examples/combination_integer_example.cpp)・[方式・表外の計算量・上限の詳細](../binomial_coefficient.md)

[アルゴリズム解説](../algorithms/binomial_coefficient.md)
