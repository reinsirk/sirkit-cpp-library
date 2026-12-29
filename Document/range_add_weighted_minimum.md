# 区間加算と最小値を取る要素の重み和

各要素に値と重みを持たせます。区間内の値に同じ数を加えながら、任意の区間の最小値と、その値を取る要素の重みの和を求められます。重みをすべて `1` にすると、最小値を取る要素の個数が分かります。[本体](../DataStructure/Range_Add_Weighted_Minimum.cpp)

例えば、初期値をすべて `0` とし、重みを `{2, 3, 7}` とします。中央の値に `4` を足すと、最小値を取るのは両端の要素です。重みの和は $2+7=9$ になります。

```cpp
const std::vector<std::uint64_t> weights{2, 3, 7};
sirkit::RangeAddWeightedMinimum<> data(weights);
data.add(1, 2, 4);
const auto result = data.all_minimum().value(); // value = 0, weight = 9
```

## 操作

要素数を $n$ とします。添字は `0` 始まりで、区間 `[l, r)` は `l` を含み `r` を含みません。いずれの更新でも重みは変わりません。

| 操作 | 内容 | 時間 |
| --- | --- | --- |
| `RangeAddWeightedMinimum(values, weights)` | 値と重みの列から構築します。 | $O(n+1)$ |
| `RangeAddWeightedMinimum(weights)` | 初期値をすべて `0` にして構築します。 | $O(n+1)$ |
| `size()` | 要素数を `int` で返します。 | $O(1)$ |
| `add(l, r, delta)` | 区間内の各値に `delta` を加えます。負の数も指定できます。 | $O(\log(n+2))$ |
| `minimum(l, r)` | 区間の最小値と、その値を取る要素の重みの和を返します。 | $O(\log(n+2))$ |
| `all_minimum()` | 列全体について同じ組を返します。 | $O(1)$ |

照会の戻り値は `std::optional<Minimum>` です。`value` が最小値、`weight` が重みの和です。対象が空なら `std::nullopt` を返します。

`minimum` と `all_minimum` はどちらも非 `const` メンバ関数です。`minimum` は、内部で保留していた加算を子の節点に反映することがあります。照会の前後で各要素の値は変わりません。

## 型と範囲

`RangeAddWeightedMinimum<T, Weight>` は、値に符号付き整数型 `T`、重みに `Weight` を使います。既定の型は順に `std::int64_t` と `std::uint64_t` です。引数は `std::span<const T>` と `std::span<const Weight>` で受け取ります。`std::vector` を渡すと各要素の型を推論します。`std::vector<bool>` は `std::span` に変換できないので、`bool` の重みを渡すときは配列などを使ってください。重みだけを渡した場合は `T` に既定の型を使います。

更新後の各要素の値は `T` に、照会で得る重みの和は `Weight` に収まるようにしてください。例えば、`T` の最小値と最大値を同じ列に入れることはできます。

`Weight` にはコピー構築とコピー代入ができる型を使います。二つの `const Weight&` を `+` で加算でき、その結果を `Weight` に変換できることも必要です。重みは添字順に足し合わせます。区間の分け方によって括弧の付け方は変わるので、加算は結合則を満たす必要があります。独自の型では、途中の和も計算できるようにしてください。

表の計算量は重みのコピーと加算に定数時間かかる場合のものです。使用領域は $O(n+1)$ です。コピーすると独立に更新でき、移動すると移動元は空になります。

- 要素数の上限は `INT_MAX` です。これを超えるか、内部配列の要素数が上限を超えると `std::length_error` を送出します。
- 値と重みの個数が異なると `std::invalid_argument`、`0 <= l <= r <= n` を満たさないと `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると、この二つの検査を省きます。

[遅延セグメント木](lazy_segment_tree.md) も使う場合は、[Lazy_Segment_Tree.cpp](../DataStructure/Lazy_Segment_Tree.cpp) を別途読み込んでください。

[使用例](../Examples/range_add_weighted_minimum_example.cpp) ／ [Verify](../Verify/current/submissions/range_add_weighted_minimum.cpp)

[アルゴリズム解説](algorithms/range_add_weighted_minimum.md)
