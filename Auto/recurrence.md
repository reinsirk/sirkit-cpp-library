# 多項式係数の漸化式

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/recurrence.hpp) · [テスト](tests/recurrence.cpp)

数列の先頭から式を推定し、まだ計算していない項を求めます。何項前まで使うか分かる場合は `guess_polynomial_recurrence`、範囲だけ決めて探す場合は `search_polynomial_recurrence` を使います。

## 式を探す

```text
guess_polynomial_recurrence<Field>(samples, order, degree, options = {})
search_polynomial_recurrence<Field>(samples, max_order, max_degree, options = {})
    → どちらも std::optional<RecurrenceGuess<Field>>
```

探す式は `p₀(n)a[n] + … + pᵣ(n)a[n+r] = 0` です。`Field` には割り算のできる型を使います。以下では `PrimeField<998244353>` で余りを求めます。

| 引数 | 渡すもの |
| --- | --- |
| `samples` | 添字0から抜けなく並べた `Field` の配列。`std::span<const Field>` として読み取ります。 |
| `order` | 位数 r。フィボナッチ数列なら直前の2項を使うので2、階乗なら直前の1項で足りるので1です。 |
| `degree` | 各係数の次数の上限 d。定数係数なら0、階乗の `a[n+1] = (n+1)a[n]` なら1です。 |
| `max_order`, `max_degree` | 探索する上限。位数を1から順に、各位数で次数を0から順に試します。 |
| `options` | `RecurrenceOptions`。末尾の `holdout_terms` 項（既定8項）を推定に使わず、答えの照合に残します。 |

この実装では推定用に少なくとも `r + (r+1)(d+1)` 項が必要です。例えば位数2、次数0で末尾2項を照合するなら合計7項以上を渡します。項数が足りないときや条件に合う式が見つからないときは `std::nullopt` です。位数0を直接指定すると `std::invalid_argument` になります。

## フィボナッチ数列の第10項を求める

例えば、フィボナッチ数列の先頭8項から式を推定し、第10項（0始まり）を求めます。末尾の2項は推定した式の照合に使います。

```cpp
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/recurrence.hpp>
#include <array>
#include <span>
#include <iostream>

int main()
{
    namespace synth = sirkit::synthesis;
    using Field = synth::PrimeField<998244353>;
    const std::array<Field, 8> samples{0, 1, 1, 2, 3, 5, 8, 13};
    const auto result = synth::guess_polynomial_recurrence<Field>(
        samples, 2, 0, {.holdout_terms = 2});
    if (!result) return 1;
    const std::array<Field, 2> initial{samples[0], samples[1]};
    std::cout << result->recurrence.term(initial, 10).value() << '\n'; // 55
}
```

リポジトリのルートに `learn_sequence.cpp` として保存します。

```sh
c++ -std=c++20 -O2 -pthread -I Auto/include -I . learn_sequence.cpp -o learn_sequence
./learn_sequence
```

出力は `55` です。自分の問題では、愚直解から得た連続した項を `samples` に渡します。`term` には先頭の `order` 項と知りたい添字を渡します。

## 位数を探索して結果を使う

上の例の `result` の宣言から `main` の末尾直前までを次のように替えてください。

```cpp
const auto result = synth::search_polynomial_recurrence<Field>(
    samples, 3, 1, {.holdout_terms = 2});
if (!result) return 1;
const auto &rule = result->recurrence;
const auto initial = std::span<const Field>(samples).first(rule.order());
const auto sequence = rule.generate(initial, 11);
std::cout << rule.order() << ' ' << sequence[10].value() << '\n'; // 2 55
std::cout << synth::polynomial_recurrence_term_fast(rule, initial, 10).value() << '\n'; // 55
```

`rule.coefficients()[j]` は `p_j` の係数を定数項から並べた列です。`generate(initial, count)` の `count` は初期項を含む総数、`term(initial, index)` の `index` は0始まりの添字です。新しい項を求めるには先頭から少なくとも位数分の項が必要です。`polynomial_recurrence_term_fast` は法998244353専用で、式、初期項、添字の順に渡します。

## 探索の設定と計算量

`search_polynomial_recurrence` に `{.holdout_terms = 2, .search_threads = 4}` を渡すと、同じ位数の複数の次数を並行して調べます。既定値は1です。並行実行でも位数と次数の小さい順に結果を確認し、最初に成立した式を返します。同時に調べる候補の行列の合計を `max_matrix_entries` 以内に収めます。並行実行には、体の演算を複数スレッドで同時に呼べる型が必要です。

既知の各 `n` で式を立てると、未知の多項式係数に関する同次線形方程式が得られます。消去して零空間から候補を取り、全係数に共通する多項式因子を除きます。学習に使わなかった末尾の項で、正規化した式が未知項を予測できるか確認します。有限個の項から将来の挙動までは確定できません。漸化式の位数を `r`、係数多項式の次数を `d`、学習用の式数を `m`、確認用の式数を `h` とします。`W=(r+1)(d+1)` とすると、位数と次数の組を1つ試すのに `O(mW² + hW)` 回の体演算と `O(mW)` の作業領域を使います。

`p_r(n)=0` では式から次の項を割り出せないので、生成時は `RecurrencePole` を送出します。係数が定数の場合は既存の `LinearRecurrenceTerm` を使います。法 998244353 では `polynomial_recurrence_term_fast` で多項式行列の区間積を使えます。最高階の係数を遷移行列の各項に掛けて分母を後からまとめて割り、積が零なら接頭区間を二分探索して最初の極を報告します。 [Kauers・Koutschan の論文](https://www.algebra.uni-linz.ac.at/people/mkauers/publications/kauers22.pdf)・[Bostan・Gaudry・Schost の論文](https://specfun.inria.fr/bostan/publications/BoGaSc07.pdf)・[多項式行列の区間積](../Document/polynomial_matrix_product.md)
