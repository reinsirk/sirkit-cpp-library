# 添字と値の範囲を指定する区間LIS

固定した数列に対して、添字と値の両方が範囲に入る要素を元の順に残し、狭義の最長増加部分列（LIS）の長さを求めます。複数の問いをまとめて渡します。

```cpp
const std::array<std::int64_t, 7> values{6, 1, 4, 2, 2, 5, 8};
const std::array<sirkit::RectangleLISQuery, 2> queries{{{1, 7, 2, 5}, {1, 7}}};
const auto lengths = sirkit::rectangle_lis_lengths(values, queries);  // {2, 4}
```

最初の問いでは `4, 2, 2, 5` が残ります。等しい値は続けて選べないので、例えば `2, 5` の長さ 2 が最長です。次の問いでは値を制限せず、`1, 2, 5, 8` を選べます。

## 範囲を指定する

```text
struct RectangleLISQuery {
    std::size_t left = 0, right = 0;
    std::int64_t minimum = std::numeric_limits<std::int64_t>::min();
    std::int64_t maximum = std::numeric_limits<std::int64_t>::max();
};
```

添字は 0 始まりで `left <= i < right`、値は **両端を含む** `minimum <= values[i] <= maximum` です。値の下限と上限は省略できます。1 件の作成は定数時間です。

## 範囲ごとの長さを求める

```text
std::vector<std::size_t> rectangle_lis_lengths(
    std::span<const std::int64_t> values,
    std::span<const RectangleLISQuery> queries);
```

`queries` の順に長さを返します。負数や重複を扱えます。`left == right`、`minimum > maximum`、該当要素がない場合の答えは 0 です。入力は変更せず、呼び出し後に参照も保持しません。

- 各問で `left <= right <= values.size()` が必要です。通常版では違反すると `std::out_of_range` を送出します。値の範囲が空でも添字の条件は同じです。
- 要素数 $n$ は $2^{30}$ 以下です。この上限や内部の 32 ビットの節点番号の上限を超えると `std::length_error` を送出します。使用できるメモリによっては上限に達する前に領域が不足します。
- 問いの数を $q$、答えの長さの総和を $s$、$H=\log_2(n+2)$ とすると、全体で $O(nH^3+qH^2+q\log(q+2)+sH+1)$ 時間、$O((n+q+1)H^2)$ 領域です。長い増加部分列を含む範囲が多いと、$s$ が大きくなります。

値域を指定せずに 1 件ずつ問い合わせる場合は、同梱の [`StaticRangeLIS`](static_range_lis.md) を使えます。

[使用例](../Examples/rectangle_lis_example.cpp) ／ [添字区間の検証](../Verify/current/submissions/rectangle_lis_static.cpp) ／ [接頭辞と値の上限の検証](../Verify/current/submissions/rectangle_lis_abc393_f.cpp)

[アルゴリズム解説](algorithms/rectangle_lis.md)
