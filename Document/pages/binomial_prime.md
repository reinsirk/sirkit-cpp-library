# 二項係数（素数法・Mint）

`PrimeBinomial<Mint>`は二項係数を素数の法で計算します。利用側が用意するAtCoder modint互換型で結果を返します。合成数法用の計算器や`BinomialOptions`は含みません。

計算量の `m` は法、`B` は表の長さ、`d` はLucasの桁数、`s` は表外の積の総項数です。積の総項数が `max_steps` を超えると `std::length_error` を送出します。

## API

### PrimeBinomial::PrimeBinomial

```text
explicit PrimeBinomial(std::int64_t max_n = 5'000'000, std::uint64_t max_steps = 1'000'000);
```

前計算の範囲と、表の範囲外で計算する積の回数上限を指定して構築します。

**制約** max_n>=0。Mintの法は素数。動的Mintの法は構築前に設定し、変更後は再構築。

**計算量** 前計算B要素にO(B)回のMint演算と高々1回の逆元計算、O(B)領域。

### PrimeBinomial::prepare

```text
void prepare(std::int64_t max_n = 5'000'000);
```

指定した範囲の計算用表を準備します。

**制約** max_n>=0。`min(max_n,m-1)` までの表が確保できること。

**計算量** 前計算B要素にO(B)回のMint演算と高々1回の逆元計算、O(B)領域。

### PrimeBinomial::factorial

```text
Mint factorial(std::int64_t n) const;
```

`n!` を法 `m` で割った余りを返します。`n!` は異なる `n` 個すべてを一列に並べる方法の数です。

**制約** `0! = 1` とします。`n < 0` または `n >= m` なら0を返します。

**計算量** 表内と `n >= m` は O(1)。表外では高々 `n` 項を掛けます。

### PrimeBinomial::has_inverse_factorial

```text
bool has_inverse_factorial(std::int64_t n) const;
```

`n!` に逆元があるかを判定します。表の大きさや計算回数の上限には依存しません。

**制約** `n < 0` は `false` です。素数の法 `m` に対して `0 <= n < m` のときだけ `true` です。

**計算量** O(1)。

### PrimeBinomial::inverse_factorial

```text
Mint inverse_factorial(std::int64_t n) const;
```

`n!` を掛けると法 `m` で1になる値を返します。

**制約** `has_inverse_factorial(n)` が `false` なら `std::domain_error` を送出します。

**計算量** 表内は O(1)。表外では `factorial(n)` に加えて逆元を1回求めます。

### PrimeBinomial::P

```text
Mint P(std::int64_t n, std::int64_t k) const;
```

異なる `n` 個から `k` 個を選んで一列に並べる方法の数 `n! / (n-k)!` を法 `m` で割った余りを返します。`(n-k)!` に逆元がない場合も使えます。

**制約** `n < 0`、`k < 0`、`k > n` なら0です。`n >= 0` で `k = 0` なら1通りです。

**計算量** 表内は O(1)。表外では高々 `k` 項を掛けます。

### PrimeBinomial::COM

```text
Mint COM(std::int64_t n, std::int64_t k) const;
```

二項係数nCkを法の剰余で返します。

**制約** n,kはint64_t。n<0・k<0・k>nは0。動的Mintの法は途中で変更しない。

**計算量** 素数法でn<法かつ準備済みならO(1)。Lucasはd桁と表外の積s項にO(d+s)回のMint演算と高々d回の逆元計算。

### PrimeBinomial::Lucas

```text
Mint Lucas(std::int64_t n, std::int64_t k) const;
```

素数法でLucasの定理によるnCkを返します。

**制約** PrimeBinomialの法は素数。合成数法には任意法クラスを使う。

**計算量** d桁の表内はO(d)。表外は積の総項数sとしてO(d+s)回の係数演算と高々d回の逆元計算。

### PrimeBinomial::H

```text
Mint H(std::int64_t n, std::int64_t k) const;
```

重複組合せnHkを返します。

**制約** 負のnまたはkでは0。0H0=1、0Hk=0（k>0）。`n+k-1` が `std::int64_t` を超えると `std::overflow_error` を送出します。

**計算量** N=n+k-1としたCOM(N,k)と同じ。素数法でN<法かつ準備済みならO(1)、表外は積の費用が加わります。

## 使用例

次の例では利用側で`<atcoder/modint>`を読み込みます。

```cpp
using Mint = atcoder::modint998244353;
sirkit::PrimeBinomial<Mint> comb(100);
const auto ways = comb.COM(10, 3); // ways.val() == 120。
const auto multi = comb.H(3, 4);  // multi.val() == 15。
const auto fact = comb.factorial(5); // fact.val() == 120。
const auto inv = comb.inverse_factorial(5); // (fact * inv).val() == 1。
const auto orders = comb.P(5, 2); // orders.val() == 20。
const bool exists = comb.has_inverse_factorial(Mint::mod()); // false。
comb.prepare(200);               // 表を広げる場合は明示する。
```

`COM` は `n >= m` なら自動でLucasの定理を使います。桁数は `d = O(1+log_m(n+1))` です。通常のmodintでは逆元の計算に O(log m) 時間かかります。動的modintの法を変えた場合は計算器を作り直してください。

前計算の既定値は500万で、実際には`min(max_n,p-1)`までを準備します。表外照会は積で求め、表を自動では広げません。構築時の`max_steps`は1照会の積の回数上限で、超過すると`length_error`です。コピー・ムーブ構築に対応しますが代入には対応しません。

[完全な使用例](../../Examples/combination_prime_example.cpp)・[共通の方式と所有・失敗時の前提](../binomial_coefficient.md)

[アルゴリズム解説](../algorithms/binomial_coefficient.md)
