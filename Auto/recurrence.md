# 多項式係数の漸化式

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/recurrence.hpp) · [テスト](tests/recurrence.cpp)

数列の先頭から式を推定し、まだ計算していない項を求めます。何項前まで使うか分かる場合は `guess_polynomial_recurrence`、範囲だけ決めて探す場合は `search_polynomial_recurrence` を使います。

[テンプレートの設定](#テンプレートの設定) · [全4オプション](#オプション) · [式が見つからないとき](#式が見つからないとき)

## テンプレートの設定

[初回設定](README.md#cmake-の初回設定)の後、`Auto/work/recurrence/recurrence_generate.cpp` を編集します。[原本](template/recurrence/recurrence_generate.cpp)ではフィボナッチ数列の先頭16項のうち、11項で式を探し、残りの5項で確かめます。

- **`Field`** は各項の計算に使う型です。原本の `sirkit::ModInt998244353` は998244353で割った余りを扱います。
- **`samples()`** は愚直解で求めた第0項からの値を順番に返します。途中の項を飛ばさずに並べます。
- **`max_order = 2`** は何項前まで使うかの上限です。フィボナッチ数列は直前の2項を足すので2です。
- **`max_degree = 0`** は係数を表す多項式の次数の上限です。足す項の係数はどちらも定数の1なので0です。階乗のように `a[n+1] = (n+1)a[n]` なら、位数と次数の上限を両方1にします。
- **`holdout = 5`** は照合用に残す末尾の項数です。`options.holdout_terms` に渡します。

## 式を探す

```text
guess_polynomial_recurrence<Field>(samples, order, degree, options = {})
search_polynomial_recurrence<Field>(samples, max_order, max_degree, options = {})
    → どちらも std::optional<RecurrenceGuess<Field>>
```

探す式は `p₀(n)a[n] + … + pᵣ(n)a[n+r] = 0` です。`Field` には割り算のできる型を使います。以下では `PrimeField<998244353>` で余りを求めます。

- `samples` は第0項から並べた配列です。`std::span<const Field>` として読み取ります。
- `guess_polynomial_recurrence` には位数 `order` と次数の上限 `degree` を渡します。位数は1以上です。0を渡すと `std::invalid_argument` が発生します。
- `search_polynomial_recurrence` には探索範囲の上限 `max_order` と `max_degree` を渡します。位数は1から、同じ位数では次数を0から順に試し、最初に成立した式を返します。

## オプション

`RecurrenceOptions` を最後の引数に渡します。テンプレートで設定を変えるときは、`main` の `const auto fit = ...` を次のように置き換えます。

```cpp
sirkit::synthesis::RecurrenceOptions options;
options.holdout_terms = holdout;
options.max_guesses = 16;
const auto fit = sirkit::synthesis::search_polynomial_recurrence<Field>(
    terms, max_order, max_degree, options);
```

### `holdout_terms`　照合用に残す項数（既定値 8）

末尾から指定した項数を除いて式を推定します。0にすると照合を省き、API の結果は `Assurance::unverified` になります。テンプレートでは少なくとも1項の予測が必要なので、1以上を指定します。

### `max_matrix_entries`　行列の要素数の上限（既定値 1,048,576）

推定用の項数を `N` とすると、位数 `r`、次数 `d` の候補に必要な行列の大きさは `(N-r)(r+1)(d+1)` 要素です。並列探索では同時に調べる候補の合計を上限内に収めます。1候補分も収まらなければ `std::length_error` が発生します。

### `max_guesses`　試す候補数の上限（既定値 128）

`search_polynomial_recurrence` で試す位数と次数の組の数です。推定用の項が足りない組は数えません。次の候補を試す前に上限に達していると `std::length_error` が発生します。

### `search_threads`　探索に使うスレッド数の上限（既定値 1）

`search_polynomial_recurrence` で同じ位数の複数の次数を並行して試します。0は `std::invalid_argument` になります。2以上にする場合は、複数スレッドから同時に演算できる `Field` を使います。結果を選ぶ順は変わりません。原本のように `max_degree = 0` なら、次数の候補は1つなので増やしても効果はありません。

## 式が見つからないとき

`No validated recurrence` が出たら、次の順に確認します。

1. **項数を確認します。** 位数 `r`、次数 `d` を試すには、照合用とは別に少なくとも `r + (r+1)(d+1)` 項が必要です。位数2、次数0、照合用5項なら合計10項以上です。
2. **探索範囲を確認します。** 項が足りない場合や範囲内に合う式がない場合、API は `std::nullopt` を返します。探索範囲を広げたら、必要な項数も計算し直します。
3. **予測できた項数を確認します。** `fit->holdout_predictions` は照合用の項のうち、式から次の値が一意に決まった項数です。`pᵣ(n) = 0` の箇所では次の値を決められません。予測が0件ならテンプレートは出力を中止します。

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

## 探索の仕組みと計算量

既知の各 `n` で式を立てると、未知の多項式係数に関する同次線形方程式が得られます。消去して零空間から候補を取り、全係数に共通する多項式因子を除きます。学習に使わなかった末尾の項で、正規化した式が未知項を予測できるか確認します。有限個の項から将来の挙動までは確定できません。漸化式の位数を `r`、係数多項式の次数を `d`、学習用の式数を `m`、確認用の式数を `h` とします。`W=(r+1)(d+1)` とすると、位数と次数の組を1つ試すのに `O(mW² + hW)` 回の体演算と `O(mW)` の作業領域を使います。

`p_r(n)=0` では式から次の項を割り出せないので、生成時は `RecurrencePole` を送出します。係数が定数の場合は既存の `LinearRecurrenceTerm` を使います。法 998244353 では `polynomial_recurrence_term_fast` で多項式行列の区間積を使えます。最高階の係数を遷移行列の各項に掛けて分母を後からまとめて割り、積が零なら接頭区間を二分探索して最初の極を報告します。 [Kauers・Koutschan の論文](https://www.algebra.uni-linz.ac.at/people/mkauers/publications/kauers22.pdf)・[Bostan・Gaudry・Schost の論文](https://specfun.inria.fr/bostan/publications/BoGaSc07.pdf)・[多項式行列の区間積](../Document/polynomial_matrix_product.md)
