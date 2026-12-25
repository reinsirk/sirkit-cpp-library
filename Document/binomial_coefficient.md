# 二項係数・階乗・順列

[整数版](../Math/Combination/Binomial_Mod.cpp)・[任意法Mint版](../Math/Combination/ModInt_Binomial.cpp)・[素数専用版](../Math/Combination/Prime_Binomial.cpp)・[使用例](../Examples/combination_integer_example.cpp)

異なる `n` 個から `k` 個を選ぶとき、順序を区別しないなら `COM(n,k)`、一列に並べるなら `P(n,k)` を使います。すべて並べる方法の数は `factorial(n)` です。どの関数も指定した法での余りを返します。

## 計算器の選び方

- [BinomialMod の使い方](pages/binomial_integer.md)　法を `1..UINT32_MAX` から選び、`std::uint32_t` で受け取ります。
- [ModIntBinomial の使い方](pages/binomial_modint.md)　AtCoder Libraryのmodintなどで受け取ります。合成数の法にも対応します。
- [PrimeBinomial の使い方](pages/binomial_prime.md)　素数の法に限ってmodintで受け取ります。照会中に表の大きさが変わらず、`const` の計算器でも使えます。

各リンク先に引数、戻り値、制約、計算量をまとめています。`n` と `k` は `std::int64_t` です。Mintは利用側で用意し、動的な法を変えたら計算器も作り直します。

## 階乗と逆階乗

`inverse_factorial(n)` は `n!` の逆元を返します。逆元があるかを調べる関数が `has_inverse_factorial(n)` です。たとえば法35では `4! = 24` に逆元があります。`5! = 120` は法と公約数5を持つため逆元がありません。

```cpp
sirkit::BinomialMod comb(35, 8); // 法35で8まで前計算する。
const auto fact = comb.factorial(4); // 24
const auto inv = comb.inverse_factorial(4); // 19。24 × 19 ≡ 1 (mod 35)。
const bool exists = comb.has_inverse_factorial(5); // false
const auto ways = comb.COM(5, 2); // 10
const auto orders = comb.P(5, 2); // 20
const auto multi = comb.H(3, 2); // 重複を許して選ぶと6通り。
```

`has_inverse_factorial(n)` が `false` の場合、`inverse_factorial(n)` は `std::domain_error` を送出します。法1では0と1が合同なので、非負の `n` に対して逆階乗も0です。負の `n` は `factorial(n)` で0、`has_inverse_factorial(n)` で `false` です。

逆階乗の存在と表の大きさは独立です。逆元があっても、計算に必要な積の項数が上限を超える場合は `std::length_error` を送出します。

## 選べない場合と空の選び方

`COM(n,k)` と `P(n,k)` は `n < 0`、`k < 0`、`k > n` なら0です。素数法では `Lucas(n,k)` も `COM(n,k)` と同じ結果を返します。合成数の法と法1には `COM` を使ってください。検査が有効なときにこれらの法で `Lucas` を呼ぶと `std::domain_error` を送出します。

重複組合せ `H(n,k)` では `k > n` も許します。空集合から0個選ぶ方法は1通り、1個以上選ぶ方法は0通りです。通常の組合せに直したときの `n+k-1` が `std::int64_t` を超えると `std::overflow_error` を送出します。

## 計算方法と計算量

素数法 `p` で `n<p` なら、階乗・逆階乗表の3か所から二項係数を求めます。`n>=p` で使うのは、p進数の各桁の二項係数を掛けるLucasの定理です。合成数の法では各素数冪 `p^e` で計算し、中国剰余定理で合成します。表外の直接積では各項から `p` の因子を取り除いてから割り算をします。

以下は固定幅整数演算をO(1)とした上界です。mを法、rを異なる素因子数、Bを全表の総要素数とします。

| 処理 | 時間・領域 |
| --- | --- |
| 任意法版の構築 | O(sqrt(m)+B+r log m)時間。法の分解を含む |
| 任意法版の`prepare` | O(B+r log m)時間、全体O(B+r)領域 |
| 素数専用版の構築・`prepare` | O(B)回のMint演算と高々1回の逆元計算、O(B)領域 |
| 準備済みの素数法で`n<p` | O(1) |
| 全桁が表に収まるLucas | d桁としてO(d)、d=O(1+log_p(n+1)) |
| 素数法の表外Lucas | 積の総項数sとしてO(d+s)回の剰余演算と高々d回の逆元計算 |
| 準備済みの合成数法 | O(Σ_p(1+log_p(n+1)))。各素数因子の桁処理とCRTを含む |
| 素数冪p^eでの表外直接積 | s=min(k,n-k)としてO((s+1)(1+log_p(n+1))+log m) |

通常のmodintの逆元計算はO(log p)です。表の自動拡張には`prepare`の費用を加えます。`H`は対応する`COM`と同じ費用です。

`has_inverse_factorial` は常に O(1) です。素数法で表があれば `factorial`、`inverse_factorial`、`P` も各 O(1) 時間で求められます。合成数の法で表があれば、逆階乗は O(1+r)、階乗と順列は各素因子 `p` につき O(1+log_p(n+1)) 時間です。直接積に切り替える場合は各素数冪につき順列は高々 `k` 項、階乗は高々 `n` 項を掛けます。逆階乗ではさらに逆元を1回計算します。

## 上限と所有

構築と `prepare` の `max_n` は省略すると5,000,000です。各素数冪 `q` について `min(max_n,q-1)` まで準備します。

表を自動拡張するのは `BinomialMod` と `ModIntBinomial` です。`PrimeBinomial` は表の外では積で計算します。表を広げるには `prepare` を呼んでください。
`table_limit`は各表の最大添字で、既定値は5,100,000です。任意法版で表を持たず積だけを使う場合は、`max_n=0`と`table_limit=0`を指定します。`max_n=0`だけでは自動拡張は止まりません。
明示的な前計算が上限を超えた場合や、積の計算回数が上限を超えた場合は`length_error`です。`SKIP_RUNTIME_CHECKS`でも計算予算・容量保護・数学的な0判定を維持します。

```cpp
sirkit::BinomialOptions options;
options.table_limit = 200'000;
options.max_multiplicative_steps = 1'000'000;
sirkit::BinomialMod prime(998244353, 100, options);
prime.prepare(200'000); // まとめて表を広げる。
const auto ways = prime.COM(10, 3); // 120
```

`PrimeBinomial`はコピー・ムーブ構築が可能で、代入には対応しません。ムーブ元は`prepare`後に再利用できます。表の確保失敗では既存結果を保ちます。Mint演算は通常のmodintと同様に例外を投げないことを想定し、任意のMint演算が投げる場合の表更新の巻き戻しは保証しません。

理論参考：[A. Granville, Arithmetic properties of Binomial Coefficients](https://dms.umontreal.ca/~andrew/Binomial/intro.html)。

[アルゴリズム解説](algorithms/binomial_coefficient.md)
