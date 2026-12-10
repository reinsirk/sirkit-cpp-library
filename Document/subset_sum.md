# 部分和の復元

非負整数列から、指定した合計を作る要素の添字を復元します。

```cpp
const std::vector<std::size_t> values{2, 4, 9};
const auto chosen = sirkit::subset_sum(values, 11);
assert((chosen && *chosen == std::vector<std::size_t>{0, 2}));
```

## `subset_sum`

```text
std::optional<std::vector<std::size_t>> subset_sum(
    std::span<const std::size_t> values, std::size_t target);
```

合計が `target` になる0始まりの添字を昇順で返します。例では添字0の値2と添字2の値9を使います。同じ値が複数あれば、異なる添字の要素として扱います。各添字は高々1回です。

解がなければ `std::nullopt`、目標0なら値を持つ空列です。添字の列を参照する前に解の有無を確認します。大きな目標値は作業用の配列も大きくなるため、目標値に合わせて利用可能な時間と領域を見積もってください。目標を $S$ として $O(n(1+S/64)+S)$ 時間・$O(S+1)$ 領域です。

[使用例](../Examples/subset_sum_example.cpp) ／ [Verify](../Verify/current/submissions/subset_sum_cards.cpp)

[アルゴリズム解説](algorithms/subset_sum.md)
