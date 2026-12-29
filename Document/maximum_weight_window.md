# 位置を選べる長方形の最大重み

幅と高さを変えずに長方形を動かし、内側の点の重みの和を最大にする位置を求めます。点の重みをすべて 1 にすると、長方形に入る点の個数を最大化できます。

## maximum_weight_window

```text
WeightedWindowMaximum maximum_weight_window(std::span<const WeightedWindowPoint> points,
                                            std::uint32_t width, std::uint32_t height);
```

左下の座標 `(left, bottom)` を整数から選び、半開長方形 `[left, left + width) × [bottom, bottom + height)` に入る点の重みを合計します。

- `WeightedWindowPoint{x, y, weight}` の座標は `std::int32_t`、重みは `std::int64_t` です。負の重みを使えます。同じ座標にある点もすべて集計します。
- 戻り値 `WeightedWindowMaximum{weight, left, bottom}` は重みの和の最大値と、それを達成する左下の座標です。最大値を取る位置が複数あるときは、そのうち一つを返します。各要素は `std::int64_t` です。
- 点を含まない位置も選べるので、最大値は 0 以上です。入力が空なら `{0, 0, 0}` を返します。入力は変更しません。

幅と高さはどちらも正の整数です。0 を指定すると `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると、この検査を省きます。

点の個数 $n$ が `INT_MAX / 2` を超えると `std::length_error`、重みの絶対値の合計が `INT64_MAX` を超えると `std::overflow_error` を送出します。この 2 つは常に検査します。

計算時間は $O(1+n\log(n+1))$、追加領域は $O(n+1)$ です。

## 使用例

負の重みを持つ左右の点を避けて、中央の点だけを含めます。

```cpp
const std::array<sirkit::WeightedWindowPoint, 3> points{{{2, 0, -2}, {10, 0, 3}, {12, 0, -4}}};
const auto best = sirkit::maximum_weight_window(points, 9, 9);
// best.weight == 3、best.left == 3
```

整数格子上で右端と上端の点も含めるなら、幅と高さに 1 ずつ足して渡します。辺の長さが整数で左下の位置を実数から選べる場合は、各座標と辺の長さを 2 倍してから、幅と高さに 1 ずつ足します。左端を隣り合う整数の間で動かしても入る点は変わらないので、その中点を調べれば十分です。下端も同様です。変換した値が引数の型に収まることを確認してください。

[使用例の全体](../Examples/maximum_weight_window_example.cpp) ／ [重みの和を求める Verify](../Verify/current/submissions/maximum_weight_window.cpp) ／ [点の個数を求める Verify](../Verify/current/submissions/maximum_weight_window_apples.cpp) ／ [同梱の基数ソート](radix_sort.md)

[アルゴリズム解説](algorithms/maximum_weight_window.md)
