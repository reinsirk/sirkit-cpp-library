# 複数の観測値をまとめた単調回帰（絶対誤差）

[GroupedIsotonicL1](../Algorithm/Grouped_Isotonic_Regression.cpp) は各位置に複数の観測値があるとき、位置ごとに代表値を一つ選びます。条件は代表値が左から非減少になることです。各観測値とその代表値の絶対差を足し、その合計を最小にします。観測値を組ごとに登録しておくと、組の並べ方や位置ごとの補正量を変えて何度でも照会できます。

```cpp
using Model = sirkit::GroupedIsotonicL1;
const Model model({{9, 7, 8}, {0, 2}, {4}});
const std::vector<Model::Term> order{{0, -3}, {1}, {2}};
const auto fit = model.fit(order); // values = {4, 4, 4}, cost = 9
```

先頭の組の観測値を全て3だけ下げてから照会しています。代表値を4にそろえると、各組の誤差の和は順に3、6、0です。

## 組の登録

```text
explicit GroupedIsotonicL1(std::vector<std::vector<std::int64_t>> groups = {});
std::size_t size() const noexcept;
bool empty() const noexcept;
```

組番号は入力順に0から付けます。各組は空にできませんが、組数が0でも構いません。各組の観測値は順不同で、重複も可能です。登録したデータは内部で整列して所有します。コピーは独立し、移動元は空になります。

観測値の総数を $N$ とすると、構築に $O(1+N\log(N+1))$ 時間と $O(N+1)$ 領域を使います。`size()` は組数を、`empty()` は組数が0かどうかを、それぞれ $O(1)$ 時間で返します。

## 代表値と最小費用

```text
struct Term { std::size_t group; std::int64_t shift = 0; };
struct Result { std::uint64_t cost; std::vector<std::int64_t> values; };

Result fit(std::span<const Term> terms) const;
std::uint64_t minimum_cost(std::span<const Term> terms) const;
```

`terms[i]` は位置 $i$ で使う組の番号と、その組の各観測値に加える整数です。同じ組を複数の位置で使えます。登録した組や引数は変更しません。

`fit` は最小費用 `cost` と、各位置で最小の最適解 `values` を返します。例えば観測値が0と2の組だけを指定すると、代表値は0です。`minimum_cost` は費用だけを返します。照会が空なら費用は0、代表値の列も空です。

項数を $k$、最長の組の観測数を $m$ とすると、64ビット固定で、どちらも $O(1+k\log(m+1))$ 時間、$O(k+1)$ 追加領域です。

## 入力と例外

- 通常版では空の組を `std::invalid_argument`、範囲外の組番号を `std::out_of_range` で拒否します。`SKIP_RUNTIME_CHECKS` を定義すると、この二つの検査を省きます。
- 1回の照会で使う観測値の総数が繰り返した分も含めて `INT64_MAX` を超えると `std::length_error` を送出します。
- 補正後の観測値が `std::int64_t` に収まらない場合や、最小費用が `std::uint64_t` に収まらない場合は `std::overflow_error` を送出します。組単独の最小費用が範囲を超える場合は登録時に検出します。

[使用例](../Examples/grouped_isotonic_regression_example.cpp) ・ [Verify](../Verify/current/submissions/grouped_isotonic_regression.cpp) ・ [各位置に観測値が一つの単調回帰](isotonic_regression.md)

[アルゴリズム解説](algorithms/grouped_isotonic_regression.md)
