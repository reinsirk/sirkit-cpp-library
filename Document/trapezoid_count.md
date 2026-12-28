# 4点から作れる台形と平行四辺形の数

平面上の整数点から4点を選び、面積が正の台形を作る組数と、そのうち平行四辺形を作る組数を求めます。長方形や正方形も両方の個数に含まれます。

## `count_trapezoids`

```text
TrapezoidCounts count_trapezoids(std::span<const TrapezoidPoint> points);
```

戻り値の `trapezoids` は台形の数、`parallelograms` は平行四辺形の数です。どちらも `std::uint64_t` で、点が4個未満のときや全点が同一直線上にあるときは0です。

`TrapezoidPoint` は `std::pair<std::int32_t, std::int32_t>` です。点数 $n$ の上限は92,682です。相異なる点を任意の順で渡します。3点以上が同一直線上にあっても構いません。入力の順序は変わりません。

既定の検査では、点数が上限を超えると `std::length_error`、上限以内で点が重複すると `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると、この検査を省きます。

時間は $O(1+n^2\log(n+1))$、追加領域は $O(n^2+1)$ です。点数の上限は線分の本数と組数を整数で表せる範囲から決めています。全点が同一直線上にある場合などを除き、全ての点対を保存できるだけのメモリが必要です。

```cpp
std::array<sirkit::TrapezoidPoint, 4> square{{{0, 0}, {2, 0}, {2, 2}, {0, 2}}};
auto counts = sirkit::count_trapezoids(square); // {1, 1}
```

平行な対辺が1組だけの台形を数えるには `counts.trapezoids - counts.parallelograms` を使います。

[使用例](../Examples/trapezoid_count_example.cpp) ／ [Verify](../Verify/current/submissions/trapezoid_count.cpp)

[アルゴリズム解説](algorithms/trapezoid_count.md)
