# 窓の増分処理

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/incremental.hpp) · [テスト](tests/incremental.cpp)

窓の中身から答えを求める関数を渡し、要素を追加・削除するたびに答えを更新する式を探します。

[テンプレートの設定](#テンプレートの設定) · [オプション](#オプション) · [式が見つからないとき](#式が見つからないとき)

```text
synthesize_incremental<Field>(training, holdout, oracle, options = {})
    -> std::optional<IncrementalGuess<Field>>
```

`training` には式の係数を決めるための配列、`holdout` にはその式の答えを確かめるための配列を渡します。どちらも `vector<Field>` の集まりで、1つの配列が1つの窓です。`oracle` は窓を受け取り、その集約値を `Field` で返す関数です。重複した配列は1回だけ照会し、学習用に含まれる配列は照合用の件数に数えません。

`Field` は割り算ができる型です。`oracle` の引数は `std::span<const Field>` です。

## テンプレートの設定

[初回設定](README.md#cmake-の初回設定)の後、`Auto/work/incremental/incremental_generate.cpp` を編集します。[原本](template/incremental/incremental_generate.cpp)は窓の総和を求める例です。

- `Field` は計算に使う型です。原本は `sirkit::ModInt998244353` を使い、生成した解答は同じ法で ACL の `static_modint` を使います。
- `brute` に窓全体から答えを求める処理を書きます。二乗和に変えるなら、`sum += x;` を `sum += x * x;` に変えます。
- `samples` は学習用の `training` です。空でない窓が最低1件必要です。平均のように空の窓で答えが定義できない場合は `{}` を除きます。
- `validation` は照合用の `holdout` です。`samples` に含まれない窓を用意してください。重複を除いて照合した窓が0件なら、成功しても `result->assurance` は `Assurance::unverified` です。1件以上で一致すると `Assurance::empirically_verified` です。

## オプション

窓の総和を求めるときは、分子を1次までに絞り、割り算を使う候補を外せます。生成プログラムで `synthesize_incremental` を呼ぶ行を次のように置き換えます。第4引数は `IncrementalOptions` です。省略した項目には既定値を使います。

```cpp
synth::IncrementalOptions options;
options.max_numerator_degree = 1;
options.max_denominator_power = 0;
options.max_samples = 8;
options.max_sample_values = 15;
options.oracle_threads = 2;
const auto result = synth::synthesize_incremental<Field>(samples, validation, brute, options);
```

### `max_numerator_degree`　分子の次数の上限（既定値 2）

窓の長さ `N`、和 `S`、二乗和 `Q` をそれぞれ1つの変数として数えます。0なら定数だけ、1なら `S` や `Q`、2なら `N × Q` や `S²` も使えます。**二乗和そのものは1次**です。

### `max_denominator_power`　分母の指数の上限（既定値 2）

分母を `N` の何乗まで許すかを指定します。0なら割り算なし、1なら平均 `S / N`、2なら母分散 `(NQ − S²) / N²` も候補にできます。母分散には分子の次数も2が必要です。

### `max_samples`　窓の合計件数（既定値 4,096）

原本は学習用5件と照合用3件で合計8件です。空の窓も1件です。

### `max_sample_values`　窓に含まれる要素数の合計（既定値 1,000,000）

原本は学習用7要素と照合用8要素で合計15要素です。件数と要素数はどちらも重複を除く前に数えます。生成した解答が処理する窓の長さには、この制限はありません。

### `oracle_threads`　愚直解を並列に呼ぶスレッド数の上限（既定値 1）

1なら順に実行します。2以上にする場合は、複数の窓から同時に `brute` を呼んでも同じ入力に同じ答えが返り、データ競合が起きないことを確認してください。

## 窓を1つずらして総和を求める

```cpp
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/incremental.hpp>
#include <iostream>
#include <span>
#include <vector>

int main()
{
    namespace synth = sirkit::synthesis;
    using Field = synth::PrimeField<998244353>;
    const std::vector<std::vector<Field>> train{{}, {1}, {8}, {-5, 1}, {2, 3, 4}};
    const std::vector<std::vector<Field>> check{{2, 4, 6}};
    const auto sum = [](std::span<const Field> a) {
        Field total = 0;
        for (auto x : a) total += x;
        return total;
    };
    const auto fit = synth::synthesize_incremental<Field>(train, check, sum);
    if (!fit) return 1;
    synth::IncrementalWindow<Field> window(fit->model);
    for (int x : {2, 4, 6}) window.push_back(x);
    window.slide(8);  // {4, 6, 8}
    if (auto answer = window.value()) std::cout << answer->value() << '\n'; // 18
}
```

`check` の `{{2, 4, 6}}` は長さ3の窓が1件です。`{{2}, {4}, {6}}` と書くと長さ1の窓が3件になります。推定した式の各項は `fit->model.terms()`、分母の指数は `fit->model.denominator_power()` で確認できます。照合後も新しく作った窓は空です。`window.value()` は `std::optional<Field>` を返し、`answer->value()` で余りを取り出します。`pop_front()` は取り除いた値を返し、空なら `std::nullopt` です。空の窓の `slide` は `std::out_of_range` になります。

## 式が見つからないとき

- `std::invalid_argument` が発生したら、分子の次数と分母の指数がそれぞれ0～2、スレッド数が1以上かを確認します。
- `std::length_error` が発生したら、`sample count budget exceeded` は件数、`sample length budget exceeded` は要素数の合計を確認します。

生成プログラムが `No matching incremental model.` と表示したら、求めたい式が次の範囲にあるか確認してください。照合で不一致が見つかると、別の式は試さずに `std::nullopt` を返します。不一致になる窓を学習用に追加し、照合には別の窓を用意します。

探索するのは、項数 `N`、和 `S`、二乗和 `Q` に関する2次以下の多項式を `N^k`（`0 ≤ k ≤ 2`）で割る式です。例えば母分散なら `(NQ-S²)/N²` です。各学習入力で集約値に分母を掛ければ、分子の未知係数に関して線形な式が得られます。使用する特徴や次数の異なる候補を低い複雑さから試し、既存の消去法で解きます。未使用入力に対して選んだ式を照合しても、未知の全入力での一致は保証されません。

入力の長さが常に同じだと、和と平均は一定の係数を掛けるだけで互いに変換できます。項数に依存する式を調べる場合は、長さや値の分布が異なる入力を学習と照合の両方に用意します。

## 更新と学習の計算量

`IncrementalWindow<Field>(fit->model)` は `push_back(x)`、`pop_front()`、`slide(x)`、`value()` を提供します。`slide` は先頭を削除して末尾に要素を追加します。各入力の `(1,x,x²)` を加減すれば要約が更新できるので、更新は窓幅によらず定数回の体演算です。評価には最大10項と、分母があれば1回の逆元計算を使います。窓の要素は削除時に実値が必要なので保持します。空窓の値は空入力を学習に含めた場合に使えます。分母を使うモデルで非空の `N` が法の倍数になる場合は `value()` が `std::domain_error` を送出します。

学習入力数を `T`、各入力の要素数の合計を `A`、試す式の形を `C`、式の単項式数を `B` とすると、オラクルの時間を除いて `O(A+CTB²)` 回の体演算と `O(TB)` の消去用領域を使います。 `oracle_threads` を指定すれば学習用、照合用それぞれの独立した照会を並列化できます。 [Opera の論文](https://arxiv.org/abs/2404.04743)
