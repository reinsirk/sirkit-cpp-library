# 区間の最大値と最小値を使う最小費用分割

[Extrema_Partition.cpp](../Algorithm/Extrema_Partition.cpp) は、整数列を指定した長さの範囲に収まる連続区間に分けます。各区間の費用を最大値と最小値から決め、費用の総和が最小になる分け方を1つ返します。

例えば、気温の記録を2〜4日ずつに分け、各区間の費用を「最高気温と最低気温の差に2を足した値」とします。

```cpp
const std::vector<int> temperatures{-2, -1, 5, 8, 9};
const auto result = sirkit::minimum_extrema_partition(
    temperatures, 2, 4, std::identity{}, std::negate<>{}, 2);
// result->cost は 9、result->boundaries は {0, 2, 5}
```

最初の2日間の費用は $1+2=3$、残り3日間の費用は $4+2=6$ です。`std::identity` と `std::negate` には `<functional>` を使います。

## 最小費用と境界を求める

```text
template <class Values, class MaxCost, class MinCost>
std::optional<sirkit::ExtremaPartition> sirkit::minimum_extrema_partition(
    const Values &values, std::size_t min_length, std::size_t max_length,
    MaxCost max_cost, MinCost min_cost, std::int64_t penalty = 0);
```

区間の最大値を $M$、最小値を $m$ とすると、その区間の費用は `max_cost(M) + min_cost(m) + penalty` です。`penalty` は区間ごとに1回加えます。列の要素と各費用には負の値も指定できます。

- `values` には `std::size(values)` で長さ $n$ が分かり、`values[i]` で0始まりの要素を読める列を渡します。
- 各区間の長さは `min_length` 以上 `max_length` 以下です。`max_length` は $n$ を超えても構いません。
- `max_cost` と `min_cost` は `std::int64_t` の値を受け取ります。同じ引数には同じ値を返してください。単調性は必要ありません。
- 列の要素と両関数の戻り値は、型の値域全体が `std::int64_t` に収まる整数型にします。

### 戻り値

分割できれば `sirkit::ExtremaPartition` が入った `std::optional` を返します。

- `cost` は `std::int64_t` で表した最小費用です。
- `boundaries` は0から $n$ までの境界を昇順に並べた `std::vector<std::size_t>` です。隣り合う境界 $l,r$ が半開区間 $[l,r)$ を表します。

費用が等しいときは、境界列を末尾から比べて最初に異なる境界が小さい方を選びます。空列なら費用は0で、境界列は `{0}` です。条件を満たす分割がなければ `std::nullopt` を返します。例えば5日間を3〜4日ずつに分けることはできません。

### 例外と整数の範囲

- `min_length` が0か `max_length` より大きい場合は `std::invalid_argument` を送出します。
- $n$ が $2^{56}$ または内部配列の容量から決まる上限を超えると `std::length_error` を送出します。
- 最小費用が `std::int64_t` に収まらない場合は `std::overflow_error` を送出します。途中の和や最適でない候補の費用はこの範囲を超えても構いません。

`SKIP_RUNTIME_CHECKS` を定義しても、長さの計算や結果の変換に必要なこれらの検査は行います。費用関数の中の計算は呼び出し側で値域に収めてください。費用関数が送出した例外は呼び出し元に伝わります。

特に `std::int64_t` の最小値の符号を反転すると、同じ型では表せません。最大値と最小値の差だけを費用にする場合は、`~x` が数学的に $-x-1$ に等しいことを利用できます。最小値の費用を `~x` とし、`penalty` に1を指定します。

```cpp
constexpr auto bottom = std::numeric_limits<std::int64_t>::min();
const std::int64_t values[]{bottom, bottom, 4, 4};
const auto inverted = [](std::int64_t x) { return ~x; };
const auto split = sirkit::minimum_extrema_partition(
    values, 2, 4, std::identity{}, inverted, 1);
// split->cost は 0、split->boundaries は {0, 2, 4}
```

### 計算量

列の長さの取得、要素の参照、両関数の計算がそれぞれ定数時間なら、時間は $O(1+n\log(n+1))$、結果を含む領域は $O(n+1)$ です。

[使用例](../Examples/extrema_partition_example.cpp) ／ [Verify](../Verify/current/submissions/extrema_partition.cpp) ／ [部分配列の最大値・最小値](subarray_extrema.md)

[アルゴリズム解説](algorithms/extrema_partition.md)
