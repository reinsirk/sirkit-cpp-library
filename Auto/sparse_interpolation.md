# 疎多項式補間

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/sparse_interpolation.hpp) · [テスト](tests/sparse_interpolation.cpp)

多項式に値を代入する関数を用意すると、係数が0でない項を復元できます。

```text
interpolate_sparse<Field>(degree_bound, term_bound, oracle, options = {})
interpolate_sparse<Field>(degree_bounds, term_bound, oracle, options = {})
    → どちらも std::optional<SparseInterpolationResult<Field>>
```

`Field` は例では `PrimeField<998244353>` です。第1引数は単変数なら `std::uint32_t`、多変数なら同じ型の配列です。

- `degree_bound` は許す最大の指数、`term_bound` は係数が0でない項の個数の上限です。例えば `3x^50 + 2` ではそれぞれ `50` と `2` で、定数項も1項に数えます。多変数版の次数上限は各変数の順に並べます。
- `oracle` は単変数版では `Field` を、多変数版では各変数の値を並べた `std::span<const Field>` を受け取り、代入した結果を `Field` で返します。
- `options` は `SparseInterpolationOptions` です。`verification_queries` に推定とは別の点で確かめる回数を指定します。既定は0回です。未使用の点が足りないと `std::length_error` になります。

## 単変数の例

次の例では `oracle` に任意の `x` で答える関数を渡し、項を復元して `x = 1` で評価します。自分の問題では `oracle` の本体を代入結果の愚直計算に置き換えます。

```cpp
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/sparse_interpolation.hpp>
#include <iostream>

int main()
{
    namespace synth = sirkit::synthesis;
    using Field = synth::PrimeField<998244353>;
    const auto oracle = [](Field x) { return Field{3} * x.pow(50) + Field{2}; };
    const auto result = synth::interpolate_sparse<Field>(
        50, 2, oracle, {.verification_queries = 3});
    if (!result) return 1;
    std::cout << result->terms.size() << ' ' << result->evaluate(Field{1}).value() << '\n'; // 2 5
}
```

## 2変数の例

`2x²y + 5` では、指数の上限は x が2、y が1です。非零項は定数項を含めて2個です。上の例に `#include <array>` と `#include <span>` を加え、`oracle` の宣言から `main` の末尾直前までを次のように替えます。

```cpp
const std::array<std::uint32_t, 2> bounds{2, 1};
const auto oracle = [](std::span<const Field> p) {
    return 2 * p[0] * p[0] * p[1] + 5;
};
const auto result = synth::interpolate_sparse<Field>(bounds, 2, oracle,
                                                     {.verification_queries = 3});
if (!result) return 1;
const std::array<Field, 2> point{3, 4};
std::cout << result->evaluate(point).value() << '\n'; // 77
for (const auto &term : result->terms)
    std::cout << term.exponents[0] << ' ' << term.exponents[1] << ' '
              << term.coefficient.value() << '\n';
```

`bounds`、`p`、`point`、`exponents` の変数の順番をそろえます。出力の各項は「x の指数、y の指数、係数」で、`2 1 2` と `0 0 5` が得られます。復元や照合に失敗すると `std::nullopt` です。照合に成功しても、上限を仮置きした場合は未知の点との一致を保証できません。

## 上限と計算量

多変数の指数を混合基数の整数に写すと、単変数の指数として扱えます。素体の標数を `p` としたとき、`∏(degree_i+1) ≤ p-1` が必要です。この条件で指数が原始根の位数 `p-1` を法として衝突するのを防ぎます。

原始根の等比数列上で評価すると、各単項式はある比を持つ等比数列になります。その和に Berlekamp–Massey 法を適用して比の候補を得ます。比から離散対数で指数を復元し、Vandermonde 系から係数を求めます。2つの候補の差は項数上限 `t` の2倍以下の等比数列の和です。相異なる比に対する Vandermonde 行列は正則なので、先頭の `2t` 評価が一致する候補は同じ多項式です。次数と項数の上限が数学的に分かっている場合に `assume_bounds = true` を指定します。

学習の照会は高々 `2t` 回で、同じ点に戻る場合は値を再利用します。未使用点で確認する場合は `verification_queries` を指定します。多項式の因数分解に加え、符号化後の次数範囲を `D` とすると、指数復元は表を共有した Baby-step Giant-step 法で期待 `O((t+1)√(D+1))` 回の体演算とハッシュ表操作を行います。 [Ben-Or・Tiwari の原論文](https://doi.org/10.1145/62212.62241)・[Massey の原論文](https://www.isiweb.ee.ethz.ch/archive/massey_pub/pdf/BI411.pdf)・[van der Hoeven・Lecerf による有限体上の補間](https://www.texmacs.org/joris/ffsparse/ffsparse.html)
