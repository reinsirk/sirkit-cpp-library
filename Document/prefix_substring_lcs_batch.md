# 接頭辞と部分文字列のLCSを一括で求める

文字列 `s` の先頭から何文字を使うかと、文字列 `t` のどの区間を使うかをまとめて渡すと、組ごとに最長共通部分列（LCS）の長さが分かります。前の答えを見て次の区間を選ぶ場合は、[1件ずつ照会できる版](prefix_substring_lcs.md) を使えます。

```cpp
const std::vector<sirkit::PrefixSubstringLCSQuery> queries{
    {2, 1, 5}, // "ab" と "bcab" から "ab" を選べる
    {2, 1, 4}, // "ab" と "bca" では "a" か "b" の一方だけ
    {0, 0, 3}  // s の接頭辞が空
};
const auto lengths = sirkit::prefix_substring_lcs_batch("abc", "zbcab", queries);
// lengths は {2, 1, 0}
```

## `PrefixSubstringLCSQuery`

```text
struct PrefixSubstringLCSQuery {
    std::uint32_t a, b, c;
};
```

`a` は `s` の接頭辞の長さ、`b` と `c` は `t` の開始位置と終了位置です。添字は0始まりで、`s[0,a)` と `t[b,c)` を比べます。右端の文字は含みません。長さも添字もバイト単位です。

## `prefix_substring_lcs_batch`

```text
std::vector<std::uint32_t> prefix_substring_lcs_batch(
    std::string_view s, std::string_view t,
    std::span<const PrefixSubstringLCSQuery> queries);
```

`queries` には上の例のように `std::vector` をそのまま渡せます。照会の順序は自由で、重複も許します。結果は入力順に並び、入力への参照は残りません。片方でも空区間なら答えは0です。照会が0件なら空の列を返します。

$M=|s|$、$N=|t|$ とします。全照会で $a\le M$、$b\le c\le N$ が必要です。通常版では違反が1件でもあると `std::out_of_range` を送出します。

照会数を $Q$ とすると、全体で最悪 $O((M+N+MN+Q+1)\log(N+2))$ 時間、$O(M+N\log(N+2)+Q+1)$ 領域です。同じ開始位置の照会が多い場合などは、ビット並列で計算を共有します。

[使用例](../Examples/prefix_substring_lcs_batch_example.cpp) ／ [Verify](../Verify/current/submissions/prefix_substring_lcs_batch.cpp)

[アルゴリズム解説](algorithms/prefix_substring_lcs_batch.md)
