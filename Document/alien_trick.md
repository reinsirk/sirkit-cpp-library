# Alien Trick

選ぶ個数をちょうど `count` に固定した最小費用を求めます。個数の制約を外した上で、1個選ぶごとに一定のペナルティを加えた最適化を繰り返します。実行可能な個数が連続し、個数ごとの整数の最小費用の差が非減少になる問題に使えます。

## CardinalityOptimum と choose_cardinality_optimum

```text
template <class Cost>
struct CardinalityOptimum {
    Cost cost{};
    std::size_t least = 0;
    std::size_t most = 0;
};

template <class Cost>
CardinalityOptimum<Cost> choose_cardinality_optimum(
    const CardinalityOptimum<Cost>& first, const CardinalityOptimum<Cost>& second);
```

`cost` はペナルティを含む最小費用、`least` と `most` は同じ費用で実現できる個数の両端です。`choose_cardinality_optimum` は費用が小さい方を選びます。同額なら小さい方の `least` と大きい方の `most` を残します。費用の比較・コピーが $O(1)$ なら1回 $O(1)$ です。

## alien_minimum_cost

```text
template <class Evaluate>
auto alien_minimum_cost(std::size_t count, std::int64_t lower, std::int64_t upper,
                        Evaluate&& evaluate)
    -> std::optional<decltype(evaluate(lower).cost)>;
```

`evaluate(p)` は「元の費用 $+p\times$ 選んだ個数」を最小にして `CardinalityOptimum<Cost>` を返します。個数を最大化するか最小化するかで同額を決め打ちすると境界の判定に必要な値を失うため、両端を集計します。

ペナルティは閉区間 `[lower, upper]` の整数を調べ、目標個数の元の費用を返します。目標を最適にするペナルティが範囲内になければ `std::nullopt` です。範囲が逆か、評価結果が `least > most` なら `std::invalid_argument` です。ペナルティと個数の変換、費用を復元する積・引き算が `Cost` に収まるようにします。候補が $R$ 個なら評価は $O(\log(R+1))$ 回、補助領域は定数個の費用と個数です。

## 使用例

```cpp
constexpr std::array costs{0, 2, 4, 9};
const auto evaluate = [&](std::int64_t p) {
    sirkit::CardinalityOptimum<std::int64_t> best{};
    for (std::size_t k = 1; k < costs.size(); ++k) {
        const auto cost = costs[k] + p * static_cast<std::int64_t>(k);
        best = sirkit::choose_cardinality_optimum(best, {cost, k, k});
    }
    return best;
};
assert(sirkit::alien_minimum_cost(1, -5, 0, evaluate) == 2);
```

この例では `p = -2` で0個、1個、2個が同額になります。実際の利用では費用表を先に作る代わりに、個数の制約を外したDPなどを `evaluate` に渡します。[使用例](../Examples/alien_trick_example.cpp)・[Verify](../Verify/current/submissions/alien_trick_abc462_f.cpp)

[アルゴリズム解説](algorithms/alien_trick.md)
