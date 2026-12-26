# 貪欲な整列規則

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/greedy.hpp) · [テスト](tests/greedy.cpp)

順序を採点する関数から、要素をどの順に並べればよいかを探します。ここでは、仕事の完了時刻に重みを掛けて足した費用を最小化します。

```text
synthesize_greedy_order<F>(exchange_pairs, holdouts, objective, options = {})
    -> std::optional<GreedySynthesisResult<F>>
find_greedy_counterexample<F>(order, items, objective, options = {})
    -> std::optional<GreedyCounterexample<F>>
smith_weighted_completion_order() -> GreedySynthesisResult<2>
```

各要素は `GreedyItem<F>`（`uint64_t` の特徴量を `F` 個持つ配列）です。例えば処理時間と重みを渡すなら `F = 2` です。

- `exchange_pairs` は、順番を入れ替えて比較したい要素2個の組を並べたものです。各ペアは `std::array<GreedyItem<F>, 2>` です。
- `holdouts` は、整列規則が最適な順序を返すか照合するための小さな要素列の集まりです。1件は `std::vector<GreedyItem<F>>` です。
- `objective` は順列全体を `std::span<const GreedyItem<F>>` で受け取り、大小を比較できる目的値を返します。既定では最小化し、`options.maximize = true` で最大化します。

## テンプレートの設定

[初回設定](README.md#cmake-の初回設定)の後、`Auto/work/greedy/greedy_generate.cpp` を編集します。[原本](template/greedy/greedy_generate.cpp)では、所要時間と重みを持つ仕事を並べます。

- `kFeatures = 2` は仕事1件の特徴量の数です。1以上を指定します。特徴量の数や順番を変えるときは、`cost`、入力例、[解答側の入出力と費用計算](template/greedy/greedy_solution.cpp)もそろえます。
- `cost` が採点関数 `objective` です。この例では各仕事の完了時刻と重みの積を足します。
- `pairs` が `exchange_pairs` です。順番を入れ替えると費用が変わるペアを用意します。
- `validation` が `holdouts` です。ペアとは別の短い列を用意します。規則が同順位とみなす仕事を含めると、並べ方によって費用が変わるケースも検査できます。

## オプション

`synthesize_greedy_order` と `find_greedy_counterexample` の第4引数に `GreedySynthesisOptions` を渡します。テンプレートは既定値を使います。次の例では、候補を8個、検査する仕事を1列あたり3件、採点を合計18回までに制限します。`main` 内の `result` を求める行を置き換えてください。

```cpp
synth::GreedySynthesisOptions options;
options.max_candidates = 8;
options.max_holdout_items = 3;
options.max_oracle_calls = 18;
const auto result = synth::synthesize_greedy_order<kFeatures>(
    pairs, validation, cost, options);
```

### `maximize`　最小化と最大化の切り替え（既定値 `false`）

`false` は費用を最小にする順序を探します。利益のように大きい値を優先するなら `options.maximize = true;` とします。反例を探すときも同じ向きを指定します。

### `max_candidates`　比較規則の候補数（既定値 128）

特徴量が `F` 個なら、単独の特徴量と2つの特徴量の比について昇順と降順を試すため、候補は `2 * F * F` 個です。この例では8個です。上限が足りないと探索を始める前に停止します。比較規則を自分で渡す `find_greedy_counterexample` では使いません。

### `max_holdout_items`　全順列を調べる1列の要素数（既定値 8）

`validation` の各列、または反例を探すために渡した列に適用します。異なる仕事が8件なら、1列で40,320通りを採点します。生成した比較関数で並べる提出時の仕事数には、この制限はありません。

### `max_oracle_calls`　採点関数の呼び出し回数（既定値 100,000）

1回の探索で使える合計回数です。異なる仕事のペアは両順序で2回、同じ仕事どうしのペアは0回です。検査用の列では、異なる順列を1回ずつ採点します。原本の例では、3ペアで6回、3件ずつの2列で12回、合計18回です。反例探索では指定した1列の順列だけを採点します。

### 探索が止まったとき

- `std::length_error` のメッセージが `greedy comparator candidate budget exhausted` なら、`max_candidates` が候補数以上か確認します。
- `greedy holdout item budget exhausted` なら1列を短くするか `max_holdout_items` を増やします。`greedy objective call budget exhausted` なら検査する順列数を減らすか `max_oracle_calls` を増やします。
- `No matching greedy order.` は候補がすべて落ちたことを表します。採点の向き、特徴量の順番、途中計算の桁あふれを確認します。目的値が `NaN` の場合は `std::invalid_argument` になります。

### 結果の読み方

`result->oracle_calls` が採点回数、`result->holdout_permutations` が検査した順列数、`result->surviving_candidates` が残った規則数です。複数残れば先頭の規則を返します。異なる順列が2通り以上ある検査用の列を使うと `result->assurance` は `empirically_verified`、それ以外は `unverified` です。どちらも未知の入力での最適性は保証しません。

## 仕事を並べて費用を求める

```cpp
#include <sirkit/synthesis/greedy.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <span>
#include <vector>

int main()
{
    namespace synth = sirkit::synthesis;
    using Job = synth::GreedyItem<2>; // {所要時間, 重み}
    const auto cost = [](std::span<const Job> jobs) {
        std::uint64_t time = 0, total = 0;
        for (auto [duration, weight] : jobs) {
            time += duration;
            total += time * weight;
        }
        return total;
    };
    const std::array pairs{std::array{Job{1, 1}, Job{2, 10}},
                           std::array{Job{2, 3}, Job{3, 4}},
                           std::array{Job{2, 2}, Job{3, 4}}};
    const std::vector<std::vector<Job>> check{{{9, 2}, {2, 3}, {5, 7}}};
    const auto fit = synth::synthesize_greedy_order<2>(pairs, check, cost);
    if (!fit) return 1;
    std::vector<Job> jobs{{7, 1}, {2, 9}};
    std::sort(jobs.begin(), jobs.end(), fit->order);
    std::cout << cost(jobs) << '\n'; // 27
}
```

所要時間2の仕事を先に終えると費用は `2×9 + 9×1 = 27` です。逆順なら `7×1 + 9×9 = 88` です。費用の途中計算も `uint64_t` に収まる例を用意します。候補が残らない場合は `std::nullopt` です。

## 自分で決めた順序の反例を探す

上の `main` の末尾に次を追加します。第1引数は比較規則、第2引数は調べたい仕事列1件、第3引数は同じ採点関数です。`feature(0, true)` は0番目の特徴量（所要時間）の降順です。

```cpp
const auto slow_first = synth::GreedyOrder<2>::feature(0, true);
const auto bad = synth::find_greedy_counterexample<2>(slow_first, jobs, cost);
if (bad) std::cout << cost(bad->sorted) << ' ' << cost(bad->better) << '\n'; // 88 27
```

`sorted` は比較規則が許す順序、`better` はそれより良い順序です。`std::nullopt` は渡した仕事列に反例がなかったことを示します。

## 最適な規則が分かっている場合

この例の条件なら `const auto rule = synth::smith_weighted_completion_order();` で比較規則を直接取得し、`std::sort(jobs.begin(), jobs.end(), rule.order);` と書けます。学習用のペアは不要です。

## 候補の選び方と計算量

単一特徴の大小と、特徴2つの比の大小から、`std::sort` に渡せる規則を探します。各学習ペアを両順序で評価し、有利な順序に反する規則を落とします。

ペアの学習に使わなかった小入力を `holdouts` に渡します。それぞれ異なる順列を全列挙して最適値を求め、同順位を含めて規則が許すすべての並びが最適なものだけを残します。この照合結果も候補の絞り込みに使います。規則が同順位と判断した2要素の順番を `std::sort` は保証しないため、並び次第で目的値が悪化することがあります。その反例として、規則が許す悪い順列とより良い順列を取得するには `find_greedy_counterexample` を使います。

全順列検査は個数が階乗で増えるため、小入力の照合に限ります。各未使用入力の異なる順列を `P` 個、残った規則を `C` 個、入力長を `n` とすると、その入力では `P` 回の目的関数呼び出しと高々 `O(PCn)` 回の比較を行います。規則が決まった後の整列では `O(n log n)` 回の比較で済みます。比の大小は整数演算で比較します。

`smith_weighted_completion_order()` は、すべての仕事が最初から実行可能な一機械・中断なしの仕事順序に対して `proven` を返します。仕事ごとに処理時間 `p` と重み `w` を持ち、重み付き完了時刻の合計を最小化します。隣り合う `a,b` を入れ替えたとき、元の順序と入れ替え後の目的値の差は `p_a w_b - p_b w_a` です。したがって `p/w` に関する逆転を除くたびに目的値が悪化しません。前後の仕事の完了時刻はこの交換で変わらないため、交換を繰り返して得る整列が全体でも最適になります。 [Smith の原論文](https://doi.org/10.1002/nav.3800030106)
