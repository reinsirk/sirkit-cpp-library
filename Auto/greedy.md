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

`sorted` は比較規則が許す順序、`better` はそれより良い順序です。`std::nullopt` は渡した仕事列に反例がなかったことを示します。どちらの探索も第4引数は `GreedySynthesisOptions` です。全列挙する1列の長さは `max_holdout_items`（既定8）、目的関数の呼び出しは `max_oracle_calls`（既定10万）で制限します。

## 最適な規則が分かっている場合

この例の条件なら `const auto rule = synth::smith_weighted_completion_order();` で比較規則を直接取得し、`std::sort(jobs.begin(), jobs.end(), rule.order);` と書けます。学習用のペアは不要です。

## 候補の選び方と計算量

単一特徴の大小と、特徴2つの比の大小から、`std::sort` に渡せる規則を探します。各学習ペアを両順序で評価し、有利な順序に反する規則を落とします。

ペアの学習に使わなかった小入力を `holdouts` に渡します。それぞれ異なる順列を全列挙して最適値を求め、同順位を含めて規則が許すすべての並びが最適なものだけを残します。この照合結果も候補の絞り込みに使います。規則が同順位と判断した2要素の順番を `std::sort` は保証しないため、並び次第で目的値が悪化することがあります。その反例として、規則が許す悪い順列とより良い順列を取得するには `find_greedy_counterexample` を使います。

全順列検査は個数が階乗で増えるため、小入力の照合に限ります。各未使用入力の異なる順列を `P` 個、残った規則を `C` 個、入力長を `n` とすると、その入力では `P` 回の目的関数呼び出しと高々 `O(PCn)` 回の比較を行います。規則が決まった後の整列では `O(n log n)` 回の比較で済みます。比の大小は整数演算で比較します。

`smith_weighted_completion_order()` は、すべての仕事が最初から実行可能な一機械・中断なしの仕事順序に対して `proven` を返します。仕事ごとに処理時間 `p` と重み `w` を持ち、重み付き完了時刻の合計を最小化します。隣り合う `a,b` を入れ替えたとき、元の順序と入れ替え後の目的値の差は `p_a w_b - p_b w_a` です。したがって `p/w` に関する逆転を除くたびに目的値が悪化しません。前後の仕事の完了時刻はこの交換で変わらないため、交換を繰り返して得る整列が全体でも最適になります。 [Smith の原論文](https://doi.org/10.1002/nav.3800030106)
