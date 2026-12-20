# 静的な長方形加算・長方形和

格子上の長方形に重みを加え、すべての加算を終えた後で長方形内の総和を求めます。1件の追加が照会に寄与する量は、2つの長方形の重なりの面積に重みを掛けた値です。

長方形は半開 `[left,right) × [bottom,top)` です。座標と重みは符号付き64ビット整数で、負の値も使えます。幅または高さが0の追加は寄与せず、空の照会の答えは0です。入力検査が有効な場合、左右または上下が逆の長方形には `std::invalid_argument` を送出します。

## `StaticRectangleAdd / StaticRectangleSumQuery`

```text
struct StaticRectangleAdd { std::int64_t left, bottom, right, top, weight; };
struct StaticRectangleSumQuery { std::int64_t left, bottom, right, top; };
```

`StaticRectangleAdd` は範囲内の整数座標ごとに重みを加え、`StaticRectangleSumQuery` は範囲内の和を照会します。

## `static_rectangle_add_rectangle_sum`

```text
template <std::uint32_t Mod = 998244353>
std::vector<std::uint32_t> static_rectangle_add_rectangle_sum(
    std::span<const StaticRectangleAdd> additions, std::span<const StaticRectangleSumQuery> queries);
```

`additions` に加算する範囲と重みを、`queries` に合計を知りたい範囲を並べます。どちらの引数にも、対応する構造体の `std::vector` をそのまま渡せます。

戻り値には照会順に答えが並びます。`i` 番目の値は全加算後の `queries[i]` の総和を `Mod` で割った余りです。総和が負の場合も、答えは0以上 `Mod` 未満になります。

`Mod` には正の32ビット符号なし整数を指定します。合成数も使えます。追加数の上限は $2^{31}-1$ 件です。追加数 $n$、照会数 $q$ に対して $O((n+q)\log(n+q+1))$ 時間・$O(n+q)$ 領域です。

## 使用例

```cpp
const std::vector<sirkit::StaticRectangleAdd> additions{{0, 0, 3, 2, 5}};
const std::vector<sirkit::StaticRectangleSumQuery> queries{{1, 0, 4, 2}, {3, 0, 4, 2}};
const auto answers = sirkit::static_rectangle_add_rectangle_sum(additions, queries);
// answers は {20, 0}
```

最初の照会が加算範囲と重なるのは `[1,3) × [0,2)` です。4個の格子点に5ずつ加えたので、合計は20になります。2番目の照会は加算範囲の右端から始まります。右端は加算範囲に含まれず、合計は0です。

法を12に変えて `sirkit::static_rectangle_add_rectangle_sum<12>(additions, queries)` と呼ぶと、`{8, 0}` が返ります。

[使用例](../Examples/static_rectangle_add_rectangle_sum_example.cpp) ／ [Verify](../Verify/current/submissions/static_rectangle_add_rectangle_sum.cpp) ／ [Library Checker](https://judge.yosupo.jp/problem/static_rectangle_add_rectangle_sum)

[アルゴリズム解説](algorithms/static_rectangle_add_rectangle_sum.md)
