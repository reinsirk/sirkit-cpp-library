# 凹数列のmin-plus畳み込み

合計 $k$ 個の品物を2か所で作るとき、1か所目で $i$ 個作る費用を $a[i]$、2か所目で $j$ 個作る費用を $b[j]$ とします。1か所目で追加の1個にかかる費用が増えないなら、合計個数ごとの最小費用を一度に求められます。

```cpp
const std::vector<std::int64_t> a{1, 4, 5}, b{0, 2};
auto c = sirkit::min_plus_convolution_concave_arbitrary(a, b);  // {1, 3, 5, 7}
```

例えば合計2個なら、1個ずつ作ると $4+2=6$、1か所目だけで2個作ると $5+0=5$ なので、`c[2]` は 5 です。

## `min_plus_convolution_concave_arbitrary`

```text
std::vector<std::int64_t> min_plus_convolution_concave_arbitrary(
    std::span<const std::int64_t> a, std::span<const std::int64_t> b);
```

- `a` は隣り合う要素の差 $a[i+1]-a[i]$ が非増加の数列です。上の例では差が 3、1 の順に並びます。
- `b` は任意の数列です。両方とも負の値や同じ値を含んで構いません。

入力の長さをそれぞれ $n,m$ とします。片方が空なら空の列を返します。それ以外では、長さ $n+m-1$ の列の各要素が

$$
c[k]=\min_{\substack{0\le i<n,\ 0\le j<m\\i+j=k}} (a[i]+b[j])
$$

となります。結果の長さは `INT_MAX` 以下、候補となる全ての和は `std::int64_t` の範囲内に収めてください。長さの上限を超えると `std::length_error`、和が範囲を外れると `std::overflow_error` を送出します。実行時検査が有効なら、`a` が凹でない場合に `std::invalid_argument` を送出します。

両方の列が空でないとき、最悪 $O(n+m\log\log(\min(n,m)+3))$ 時間、戻り値を除いて $O(\min(n,m)+1)$ 領域です。

[使用例](../Examples/concave_min_plus_convolution_example.cpp) ／ [Verify](../Verify/current/submissions/min_plus_convolution_concave_arbitrary.cpp)

[アルゴリズム解説](algorithms/concave_min_plus_convolution.md)
