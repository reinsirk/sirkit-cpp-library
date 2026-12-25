# 剰余行列の累乗

[Matrix_Power.cpp](../Math/Matrix_Power.cpp) は、正方行列 $A$ の $k$ 乗と、その結果を列ベクトル $v$ に掛けた $A^k v$ を、指定した法で計算します。[Matrix](matrix.md) を同梱しているので、このファイルだけで使えます。

- `a` は $n$ 行 $n$ 列の `sirkit::Matrix<std::uint32_t>` です。$n=0$ でも使えます。
- `Mod` はコンパイル時に指定する正の 32 ビット符号なし整数です。既定値は $998244353$ です。合成数や $1$ も指定できます。
- 行列とベクトルの各成分は $0$ 以上 `Mod` 未満にそろえます。返り値も同じ範囲です。入力は変更しません。

## MatrixPowerApplyMod

```text
template <std::uint32_t Mod = 998244353>
std::vector<std::uint32_t> MatrixPowerApplyMod(
    const Matrix<std::uint32_t>& a, std::uint64_t k,
    std::span<const std::uint32_t> v);
```

初期状態 `v` に遷移 `a` を `k` 回適用し、長さ $n$ の列ベクトルを返します。`v` には長さ $n$ の `std::vector` や `std::array` を渡せます。`k=0` の答えは `v` のコピーです。

たとえば、フィボナッチ数の隣り合う 2 項を $(F_{i+1},F_i)$ の順に並べます。次の遷移を 10 回適用すると $(F_{11},F_{10})$ が得られます。

```cpp
const sirkit::Matrix<std::uint32_t> step{{1, 1}, {1, 0}};
const std::vector<std::uint32_t> initial{1, 0};
const auto state = sirkit::MatrixPowerApplyMod(step, 10, initial); // {89, 55}
```

法が $2^{30}$ 以下の素数なら $O(1+n^3+n^2\log(k+2))$ 時間です。その他の法では最悪 $O(1+n^3\log(k+2))$ 時間かかります。追加領域はどちらも $O(1+n^2)$ です。

## MatrixPowerMod

```text
template <std::uint32_t Mod = 998244353>
Matrix<std::uint32_t> MatrixPowerMod(
    const Matrix<std::uint32_t>& a, std::uint64_t k);
```

$A^k$ を $n$ 行 $n$ 列の行列で返します。`k=0` の答えは単位行列です。法が $1$ のときは対角成分も $0$ になります。

複数の初期状態で同じ遷移を使うなら、累乗を一度求め、各状態を列に並べて `MatrixProductMod` で掛けます。法は両方の関数でそろえてください。

```cpp
const sirkit::Matrix<std::uint32_t> a{{1, 1}, {1, 0}};
const auto ten = sirkit::MatrixPowerMod<100>(a, 10);
const sirkit::Matrix<std::uint32_t> columns{{1, 2}, {0, 1}};
const auto answers = sirkit::MatrixProductMod<100>(ten, columns);
// 1 列目は {89, 55}、2 列目は {33, 44}。
```

最悪 $O(1+n^3\log(k+2))$ 時間、追加領域は $O(1+n^2)$ です。法が $2^{30}$ 以下の素数で、同伴行列への分解に成功すると $O(1+n^3+n^2\log(k+2))$ 時間になります。分解できないときは二分累乗で正確に計算します。

## 共通の挙動

各行に非零成分が高々 1 個しかない行列では、どちらの操作も $O(1+n^2+n\log(k+2))$ 時間で計算できます。置換行列や対角行列がこの条件を満たします。

小さい素数での基底分解やベクトルへの作用では、AVX2 を有効にしてコンパイルすると行の積和に AVX2 命令を使います。`SIRKIT_DISABLE_SIMD` を定義すると、同梱の行列積も含めて専用実装を使いません。

入力検査が有効なときは、行列が正方形でない、ベクトルの長さが合わない、成分が範囲外のいずれかで `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると、これらの条件は呼び出し側で保証する必要があります。

[使用例](../Examples/matrix_power_example.cpp) ・ [Verify（Pow of Matrix）](https://judge.yosupo.jp/problem/pow_of_matrix)

[アルゴリズム解説](algorithms/matrix_power.md)
