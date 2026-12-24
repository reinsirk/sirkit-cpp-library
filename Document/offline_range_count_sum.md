# 区間内で上限以下の要素を数えて合計する

固定した整数列と照会をまとめて渡すと、各区間で上限以下の値が何個あり、合計がいくつかを求めます。例えば `{-2, 5, 3, 3}` のうち 3 以下の値は `-2, 3, 3` の 3 個で、和は 4 です。

照会を受け取るたびに答えたい場合や、値とは別の重みを合計したい場合は [WeightedWaveletMatrix](weighted_wavelet_matrix.md) を使えます。

## `RangeUpperBoundQuery` と `RangeCountSum`

```text
template <class T = std::int32_t>
    requires (std::same_as<T, std::int32_t> || std::same_as<T, std::uint32_t>)
struct RangeUpperBoundQuery {
    using value_type = T;
    std::size_t left, right;
    T upper;
};

struct RangeCountSum {
    std::uint32_t count;
    std::int64_t sum;
    bool operator==(const RangeCountSum &) const = default;
};
```

`T` は `std::int32_t` か `std::uint32_t` です。添字は 0 始まりで、`left` 以上 `right` 未満の位置を調べます。値が `upper` と等しい要素も含め、同じ値が複数あればその個数だけ数えます。

`count` は条件を満たす要素の個数、`sum` はその値の合計です。空区間や該当する値がない区間ではどちらも 0 です。結果の等価比較は両方のフィールドを比べ、定数時間で終わります。

## `offline_range_count_sum_leq`

```text
template <class Queries>
    requires std::ranges::sized_range<const Queries> && std::ranges::random_access_range<const Queries>
std::vector<RangeCountSum> offline_range_count_sum_leq(
    std::span<const typename std::ranges::range_value_t<const Queries>::value_type> values,
    const Queries &queries);
```

`values` は型 `T` の値が連続して並ぶ配列です。`queries` には `RangeUpperBoundQuery<T>` の列を渡します。どちらも `std::vector` をそのまま使えます。結果は照会と同じ順で、入力を変更しません。照会が 0 件なら空の配列を返します。

配列の長さ $n$ と照会数 $q$ はどちらも `INT32_MAX` 以下です。この範囲では和が必ず `std::int64_t` に収まります。

- $n$ または $q$ が上限を超えると `std::length_error` を送出します。
- 入力検査が有効なとき、`0 <= left <= right <= n` を満たさない照会には `std::out_of_range` を送出します。

実行時間は $O((n+q+1)\log(n+2))$、追加領域は $O(n+q+1)$ です。

## 使用例

```cpp
const std::vector<std::int32_t> values{-2, 5, 3, 3, 8};
const std::vector<sirkit::RangeUpperBoundQuery<>> queries{
    {0, 4, 3}, {1, 5, 5}, {2, 2, 3}, {0, 5, -1}};
const auto answers = sirkit::offline_range_count_sum_leq(values, queries);
// (個数, 和) は順に (3, 4), (3, 11), (0, 0), (1, -2)
```

[使用例](../Examples/offline_range_count_sum_example.cpp) ／ [Verify](../Verify/current/submissions/offline_range_count_sum.cpp) ／ [Library Checker](https://judge.yosupo.jp/problem/static_range_sum_with_upper_bound)

[アルゴリズム解説](algorithms/offline_range_count_sum.md)
