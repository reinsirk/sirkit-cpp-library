# 指定した和の長方形を数える

整数のグリッドで、マスの値の合計が指定した値になる長方形を数えます。負の値も扱えます。

## `count_subrectangles_with_sum`

```text
template <typename ValueAt>
std::uint64_t count_subrectangles_with_sum(int height, int width, std::int64_t target,
                                         ValueAt value_at);
```

高さ `height`、幅 `width` のグリッドから、合計が `target` になる空でない長方形の個数を返します。高さか幅が 0 なら、`value_at` を呼ばずに 0 を返します。

`value_at(row, col)` には元のグリッドの行番号と列番号を 0 始まりで渡します。戻り値は `std::int64_t` に収まる整数です。同じマスを複数回読むことがあります。同じ座標には常に同じ値を返してください。

高さと幅は非負です。高さが幅以下なら、連続する行を選んだ帯ごとに列の和を求め、左から累積和を取ります。縦長なら行と列を入れ替えて計算します。列の和と累積和はどちらも `std::int64_t`、答えは `std::uint64_t` の範囲に収まる必要があります。

通常版では、高さか幅が負なら `std::invalid_argument`、和や個数が上の範囲を超えたら `std::overflow_error` を送出します。`SKIP_RUNTIME_CHECKS` でこれらの検査を省けます。

短い辺を $S$、長い辺を $L$ とします。`value_at` が $O(1)$ 時間なら、計算時間は期待 $O(1+S^2L)$、ハッシュの衝突が集中しても最悪 $O(1+S^2L\log(L+1))$ です。追加領域は $O(1+L)$ です。

対応する CPU では累積和の単調性を調べる処理の一部に AVX2 を使います。`SIRKIT_DISABLE_SIMD` を定義すると、この処理を標準 C++ だけで実行します。

## 使用例

```cpp
const int grid[2][2]{{1, -1}, {-1, 1}};
const auto count = sirkit::count_subrectangles_with_sum(2, 2, 0, [&](int row, int col)
{
    return grid[row][col];
});
assert(count == 5);
```

[実装](../Algorithm/Target_Sum_Subrectangles.cpp)・[使用例の全体](../Examples/target_sum_subrectangles_example.cpp)・[Verify](../Verify/current/submissions/target_sum_subrectangles.cpp)

[アルゴリズム解説](algorithms/target_sum_subrectangles.md)
