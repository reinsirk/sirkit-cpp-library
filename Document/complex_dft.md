# 任意長の複素離散フーリエ変換（DFT）

[Math/Complex_DFT.cpp](../Math/Complex_DFT.cpp) の `sirkit::ComplexDFT` は任意の長さの複素数列を変換できます。素数長でも 0 を補う必要はありません。同じ長さの列には次の例の `plan` を繰り返し使えます。

```cpp
std::vector<std::complex<double>> a{1, 2, 3, 4, 5};
sirkit::ComplexDFT plan(a.size());
plan.forward(a);  // a[0] は元の列の総和 15 に近い値
plan.inverse(a);  // 丸め誤差の範囲で元の列に戻る
```

[長さ 5 の巡回畳み込みの例](../Examples/complex_dft_example.cpp)・[巡回シフトごとにビット OR の総和を求める Verify](../Verify/current/drivers/complex_dft_abc291_g_main.cpp)

計算には `double` を使います。入力と途中の計算結果が有限な範囲で使ってください。誤差の大きさは入力に依存し、整数に丸めても正解を保証できません。素数を法として厳密に畳み込みたい場合は [NTT](ntt.md) を使えます。

## 構築

```text
explicit ComplexDFT(std::size_t n = 0);
```

変換する列の長さ `n` を渡します。長さ 0 と 1 では順変換も逆変換も列を変更しません。

例えば $200000=2^6\cdot 5^5$ では長さを変えずに FFT を行います。素数長の $200003$ では、内部で長さ $524288$ の巡回畳み込みを使います。

| 長さ $n$ | 内部の FFT の長さ $m$ | 構築時間 |
| --- | --- | --- |
| 0 または 1 | 変換なし | $O(1)$ |
| 素因数が 2、3、5 に限られる | $n$ | $O(n)$ |
| それ以外 | $2n-2$ 以上の最小の 2 のべき乗 | $O(n\log(n+1))$ |

$n$ または $m$ が `std::vector<std::complex<double>>{}.max_size()` を超えると `std::length_error` を投げます。上限内でもメモリを確保できない場合があります。

構築時に $O(n+1)$ 領域を確保します。各変換で作業領域を再利用するため、同じオブジェクトで複数の変換を同時に実行しないでください。

## 長さと空判定

```text
std::size_t size() const noexcept;
bool empty() const noexcept;
```

`size()` は長さ $n$、`empty()` は $n=0$ かどうかを返します。どちらも $O(1)$ 時間です。

## 順変換

```text
void forward(std::span<std::complex<double>> data);
```

長さ $n$ の書き換え可能な列を渡します。元の列を $x$、虚数単位を $i$ として、`data[k]` を次の値で上書きします。周波数の添字 $k$ は $0$ から $n-1$ までの昇順です。

$$
X_k=\sum_{j=0}^{n-1}x_j\exp(-2\pi i jk/n).
$$

順変換と逆変換はどちらも、検査有効時に長さが異なると、書き換える前に `std::invalid_argument` を投げます。`SKIP_RUNTIME_CHECKS` を定義すると、この検査を省きます。変換後に `data` への参照は保持しません。

順変換は $O(1+n\log(n+1))$ 時間、構築済みの領域のほかに $O(1)$ 領域を使います。

## 逆変換

```text
void inverse(std::span<std::complex<double>> data);
```

順変換と同じ順序で長さ $n$ の列 $X$ を渡します。指数の符号を正にして、総和を $n$ で割った値で `data[j]` を上書きします。

$$
x_j=\frac{1}{n}\sum_{k=0}^{n-1}X_k\exp(2\pi i jk/n).
$$

逆変換は $O(1+n\log(n+1))$ 時間、構築済みの領域のほかに $O(1)$ 領域を使います。

## コピーと移動

```text
ComplexDFT(const ComplexDFT &);
ComplexDFT(ComplexDFT &&other) noexcept;
ComplexDFT &operator=(ComplexDFT other) noexcept;
```

コピーは独立した作業領域を持ちます。別のオブジェクトへ移動すると移動元の長さは 0 になり、自己代入では長さを保ちます。

コピー構築は $O(n+1)$ 時間・領域、移動構築は $O(1)$ 時間・追加領域です。代入には引数の構築に加え、代入前の長さを $d$ として古い配列の破棄に $O(d+1)$ 時間かかります。

[任意の長さの DFT を混合基数 FFT と巡回畳み込みで求める仕組み](algorithms/complex_dft.md)
