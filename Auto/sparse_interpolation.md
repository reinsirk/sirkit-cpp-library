# 疎多項式補間

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/sparse_interpolation.hpp) · [テスト](tests/sparse_interpolation.cpp)

多項式に値を代入する関数を用意すると、係数が0でない項を復元できます。

[テンプレートの設定](#テンプレートの設定) · [全7オプション](#オプション) · [復元できないとき](#復元できないとき)

## テンプレートの設定

[初回設定](README.md#cmake-の初回設定)の後、`Auto/work/sparse_interpolation/sparse_interpolation_generate.cpp` を編集します。[原本](template/sparse_interpolation/sparse_interpolation_generate.cpp)では `3 - 2x + 7x^1000` を復元します。

- **`Field`** は代入と係数計算に使う型です。原本の `sirkit::ModInt998244353` は998244353で割った余りを扱います。
- **`brute(x)`** は与えられた `x` での値を返す愚直解です。`interpolate_sparse` の `oracle` に渡します。
- **`max_degree = 1000`** は最大の指数の上限です。原本では最も次数が高い項が `7x^1000` です。
- **`max_terms = 3`** は係数が0でない項数の上限です。定数項の3も数えます。この値は第2引数の `term_bound` に渡します。
- **`verification_queries = 8`** は復元後の照合回数です。原本では復元に6回、照合に8回、合計14回 `brute` を呼び、ビルド時に `3 terms, 14 queries` と表示します。

## 関数

```text
interpolate_sparse<Field>(degree_bound, term_bound, oracle, options = {})
interpolate_sparse<Field>(degree_bounds, term_bound, oracle, options = {})
    → どちらも std::optional<SparseInterpolationResult<Field>>
```

`Field` は例では `PrimeField<998244353>` です。第1引数は単変数なら `std::uint32_t`、多変数なら同じ型の配列です。

- `degree_bound` は許す最大の指数、`term_bound` は係数が0でない項の個数の上限です。例えば `3x^50 + 2` ではそれぞれ `50` と `2` で、定数項も1項に数えます。多変数版の次数上限は各変数の順に並べます。
- `oracle` は単変数版では `Field` を、多変数版では各変数の値を並べた `std::span<const Field>` を受け取り、代入した結果を `Field` で返します。

## オプション

`SparseInterpolationOptions` を最後の引数に渡します。テンプレートの `main` にある `const auto fit = ...` を次のように置き換えると、愚直解の呼び出しを合計20回までに制限できます。

```cpp
sirkit::synthesis::SparseInterpolationOptions options;
options.verification_queries = 8;
options.max_oracle_calls = 20;
const auto fit = sirkit::synthesis::interpolate_sparse<Field>(
    max_degree, max_terms, brute, options);
```

### `assume_bounds`　上限の正しさを保証するか（既定値 `false`）

次数と項数が指定範囲に収まると証明できるときだけ `true` にします。この前提で復元に成功すると `fit->assurance` は `Assurance::proven` になります。照合回数は変わりません。

### `verification_queries`　追加で照合する点の数（既定値 0）

推定に使わなかった点で、候補と愚直解の答えを比べます。`assume_bounds = false` なら、0回で `Assurance::unverified`、1回以上照合して一致すれば `Assurance::empirically_verified` です。未知の点での一致までは保証できません。

### `seed`　乱数の初期値（既定値 0）

候補の復元と照合点の選択に使います。同じ条件で結果を再現するときは固定し、別の照合点を試したいときは値を変えます。

### `max_oracle_calls`　愚直解を呼べる回数（既定値 1,024）

推定と照合の合計です。推定で必要な回数は最大で `term_bound` の2倍です。`fit->oracle_calls` が実際の合計、`fit->verification_calls` がそのうち照合に使った回数です。

### `max_terms`　復元処理で扱う項数の上限（既定値 128）

テンプレートの同名の定数は、多項式について利用者が見積もった項数です。こちらは処理量を制限する設定です。`term_bound` と次数範囲に収まる単項式の総数のうち、小さい方が `options.max_terms` 以下である必要があります。

### `max_baby_steps`　指数の復元に使う表の大きさの上限（既定値 65,536）

表の要素数を制限します。メモリを抑えるために小さくした場合、必要な表が収まらないと復元を中止します。

### `oracle_threads`　愚直解を並行して呼ぶスレッド数（既定値 1）

推定時の代入を並行して行います。照合は順番に行います。0を指定すると `std::invalid_argument` が発生します。2以上にする場合は、複数スレッドから同時に呼べる `brute` を用意します。

## 復元できないとき

- `No matching sparse polynomial` は、復元や照合に失敗して API が `std::nullopt` を返したときの表示です。定数項の数え忘れや、最大の指数が上限を超えていないかを確認します。
- `sample or term budget exceeded` なら `options.max_terms` と `max_oracle_calls`、`baby-step budget exceeded` なら `max_baby_steps` を確認します。いずれも `std::length_error` です。
- `insufficient unused verification points` は照合に使える点が足りないために起きる `std::length_error` です。`verification_queries` を減らします。
- `degree box collides modulo p-1` は、次数の範囲が広すぎるときの `std::invalid_argument` です。[上限と計算量](#上限と計算量)の条件を確認します。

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
