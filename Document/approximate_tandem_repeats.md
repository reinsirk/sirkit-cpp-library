# 隣り合う区間の近似反復

`sirkit::adjacent_repeat_counts_by_period` は、同じ長さの区間を2つ続けて取り出したとき、対応する要素がちょうど $k$ か所異なる出現を数えます。区間の長さごとに個数を返すので、完全に繰り返す部分や、少しだけ違う繰り返しを探せます。

```cpp
const auto exact = sirkit::adjacent_repeat_counts_by_period("ababab");
assert((exact == std::vector{0, 0, 3, 0}));

const std::vector<int> values{1, 2, 1, 3, 1, 2, 1};
const auto counts = sirkit::adjacent_repeat_counts_by_period(values, 1);
assert((counts == std::vector{0, 6, 4, 0}));
const auto total = std::accumulate(counts.begin(), counts.end(), std::int64_t{0});
assert(total == 10);
```

`ababab` では長さ2の区間が完全に一致する組が3個あります。開始位置は0、1、2です。整数列では長さ1で6個、長さ2で4個の組が1か所だけ異なります。

## `adjacent_repeat_counts_by_period`

```text
template <class Sequence>
    requires requires(const Sequence &s, std::size_t i) {
        { s.size() } -> std::convertible_to<std::size_t>;
        { s[i] < s[i] } -> std::convertible_to<bool>;
    }
std::vector<int> adjacent_repeat_counts_by_period(const Sequence &sequence, int k = 0);

std::vector<int> adjacent_repeat_counts_by_period(std::string_view text, int k = 0);
```

列の長さを $n$ とします。戻り値の長さは $\lfloor n/2\rfloor+1$ です。添字0の値は常に0で、$1\le d\le\lfloor n/2\rfloor$ に対し、添字 $d$ の値は次の両方を満たす開始位置 $i$ の個数です。

- $0\le i\le n-2d$。
- 半開区間 $[i,i+d)$ と $[i+d,i+2d)$ の対応する要素が異なる位置の個数（ハミング距離）が $k$。

出現同士が重なっていても、開始位置ごとに数えます。$k=0$ が完全一致で、$k>d$ ならその長さでの個数は0です。長さ0と1の列には `{0}` を返します。

長さごとの個数は `int` に収まりますが、すべての長さの個数を合計する場合は `std::int64_t` を使ってください。例えば全要素が等しい長さ20万の列では、完全一致の組が合計100億個あります。

### 引数と制約

- `sequence` には `std::vector`、`std::array`、`std::span`、文字列など、`size()` と0始まりの添字で読める列を渡せます。入力を変更せず、入力への参照も保持しません。
- 要素の `<` は狭義弱順序とし、`a < b` と `b < a` がともに偽なら同じ要素とみなします。要素のコピーや `==` は不要です。
- `std::string_view` は1バイトを1要素として扱います。NUL を含むときは長さも明示してください。
- 列長の上限は `INT_MAX - 2` で、$k\ge0$ が必要です。列が長すぎると `std::length_error` を送出します。通常版で $k<0$ なら `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると負の $k$ の検査を省きますが、列長の上限は常に検査します。

### 計算量

添字アクセス、`size()`、比較が $O(1)$ なら、時間は $O(1+(k+1)n\log(n+1))$、追加領域は $O(n+1)$ です。$k>\lfloor n/2\rfloor$ のときは $O(n+1)$ 時間で全要素が0の列を返します。

## 関連する操作

最小周期を持つ極大な反復区間を列挙するには[Run Enumerate](run_enumerate.md)を使えます。同梱の[接尾辞配列](suffix_array.md)と[静的区間最小値](static_range_minimum.md)も単独で利用できます。

[使用例](../Examples/approximate_tandem_repeats_example.cpp) ／ [Verify](../Verify/current/submissions/approximate_tandem_repeats.cpp)

[アルゴリズム解説](algorithms/approximate_tandem_repeats.md)
