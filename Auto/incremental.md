# 窓の増分処理

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/incremental.hpp) · [テスト](tests/incremental.cpp)

窓の中身から答えを求める関数を渡し、要素を追加・削除するたびに答えを更新する式を探します。

```text
synthesize_incremental<Field>(training, holdout, oracle, options = {})
    -> std::optional<IncrementalGuess<Field>>
```

`training` には式の係数を決めるための配列、`holdout` にはその式の答えを確かめるための配列を渡します。どちらも `vector<Field>` の集まりで、1つの配列が1つの窓です。`oracle` は窓を受け取り、その集約値を `Field` で返す関数です。重複した配列は1回だけ照会し、学習用に含まれる配列は照合用の件数に数えません。

`Field` は割り算ができる型です。`oracle` の引数は `std::span<const Field>` です。第4引数の `IncrementalOptions` では分子の次数と分母の指数を `max_numerator_degree` と `max_denominator_power` で制限します。どちらも既定は2です。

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

`fit` が空なら、学習入力の長さや値を変えて、求めたい式が次の範囲にあるか確認してください。

探索するのは、項数 `N`、和 `S`、二乗和 `Q` に関する2次以下の多項式を `N^k`（`0 ≤ k ≤ 2`）で割る式です。例えば母分散なら `(NQ-S²)/N²` です。各学習入力で集約値に分母を掛ければ、分子の未知係数に関して線形な式が得られます。使用する特徴や次数の異なる候補を低い複雑さから試し、既存の消去法で解きます。未使用入力に対して選んだ式を照合しても、未知の全入力での一致は保証されません。

入力の長さが常に同じだと、和と平均は一定の係数を掛けるだけで互いに変換できます。項数に依存する式を調べる場合は、長さや値の分布が異なる入力を学習と照合の両方に用意します。

`IncrementalWindow<Field>(fit->model)` は `push_back(x)`、`pop_front()`、`slide(x)`、`value()` を提供します。`slide` は先頭を削除して末尾に要素を追加します。各入力の `(1,x,x²)` を加減すれば要約が更新できるので、更新は窓幅によらず定数回の体演算です。評価には最大10項と、分母があれば1回の逆元計算を使います。窓の要素は削除時に実値が必要なので保持します。空窓の値は空入力を学習に含めた場合に使えます。分母を使うモデルで非空の `N` が法の倍数になる場合は `value()` が `std::domain_error` を送出します。

学習入力数を `T`、各入力の要素数の合計を `A`、試す式の形を `C`、式の単項式数を `B` とすると、オラクルの時間を除いて `O(A+CTB²)` 回の体演算と `O(TB)` の消去用領域を使います。 `oracle_threads` を指定すれば学習用、照合用それぞれの独立した照会を並列化できます。 [Opera の論文](https://arxiv.org/abs/2404.04743)
