# 1 要素を置き換えた後の最長増加部分列

同じ整数列に対して「位置 $i$ の値を $x$ に置き換えると、最長増加部分列（LIS）の長さはいくつになるか」をまとめて調べます。各照会は独立です。編集を順に反映する場合は [DynamicLIS](dynamic_lis.md) を使えます。

## `lis_point_replacement_lengths`

```text
template <bool Strict = true, detail::LISReplacementRange Sequence, detail::LISReplacementRange Replacements>
    requires detail::LISReplacementInteger<std::ranges::range_value_t<const Sequence>> &&
             detail::LISReplacementInteger<typename std::ranges::range_value_t<const Replacements>::first_type> &&
             detail::LISReplacementInteger<typename std::ranges::range_value_t<const Replacements>::second_type>
std::vector<std::size_t> lis_point_replacement_lengths(
    const Sequence &values, const Replacements &replacements);
```

`values` に元の列、`replacements` に `std::pair{位置, 新しい値}` の列を渡します。戻り値には元の列を 1 か所だけ変更したときの LIS の長さが照会順に並びます。同じ位置を何度指定しても構いません。照会がなければ空の列を返します。

- 既定では狭義増加です。隣り合う値が等しくてもよい非減少部分列には `<false>` を指定します。
- どちらの引数も `const` で長さを取得でき、ランダムアクセスできる範囲です。`std::vector`、`std::array`、`std::span` などが使えます。
- 元の値、位置、新しい値は `bool` を除く 64 ビット以下の整数です。符号付きと符号なしを混ぜても、整数としての大小を比較します。
- 入力を変更しません。戻り値は入力の破棄後も使えます。

列の長さを $n$、照会数を $q$ とします。位置は 0 始まりで、指定できる範囲は $0\le i<n$ です。範囲外の位置を渡すと `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると位置の検査を省きます。

容量の検査は常に有効です。$n$ または $q$ が `std::vector<std::size_t>` の `max_size()` を超えると `std::length_error` を送出します。

元の列の LIS の長さを $L$ とすると、時間は $O(1+(n+q)\log(L+2))$、追加領域は $O(1+n+q)$ です。

## 使用例

```cpp
const std::array a{1, 3, 2, 5};
using Edit = std::pair<int, int>;
const std::array edits{Edit{2, 4}, Edit{0, 6}, Edit{2, 2}, Edit{1, 2}};

const auto strict = sirkit::lis_point_replacement_lengths(a, edits);
assert((strict == std::vector<std::size_t>{4, 2, 3, 3}));

const auto weak = sirkit::lis_point_replacement_lengths<false>(a, edits);
assert((weak == std::vector<std::size_t>{4, 2, 3, 4}));
```

最初の照会では列が `{1, 3, 4, 5}` になり、4 要素を選べます。最後の照会では `{1, 2, 2, 5}` になります。二つの `2` を両方選べるのは非減少の場合です。

[本体](../Algorithm/LIS_Point_Replacements.cpp)・[使用例](../Examples/lis_point_replacements_example.cpp)・[AtCoder Verify](../Verify/current/submissions/lis_point_replacements.cpp)

[アルゴリズム解説](algorithms/lis_point_replacements.md)
