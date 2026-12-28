# 距離が指定値以下の点対の列挙

[Radius_Pairs.cpp](../Geometry/Radius_Pairs.cpp) は、平面上の整数座標の点から、ユークリッド距離が指定した半径以下になる2点の組を列挙します。全件を辞書順に受け取るには `sirkit::geo::radius_pairs`、1組ずつ処理したり途中で止めたりするには `sirkit::geo::for_each_radius_pair` を使います。

```cpp
const std::vector<std::pair<int, int>> points{{-3, 0}, {0, 4}, {0, 4}, {8, 0}};
const auto pairs = sirkit::geo::radius_pairs(points, 5);
// pairs は {(0, 1), (0, 2), (1, 2)}
```

点の番号は入力順に0から付けます。最初の点と2番目の点の距離はちょうど5です。2番目と3番目の点は同じ座標にありますが、別の点として扱うため、この2点の組も結果に入ります。

## 点と半径

`points` は `std::size(points)` で点数を取得でき、`for (const auto &[x, y] : points)` で座標を読める列です。次のような型の点を渡せます。

- `std::pair<int, int>`
- `std::array<std::int64_t, 2>`
- [Point.cpp](../Geometry/Point.cpp) で定義する `sirkit::geo::PointI`

座標は型の値域全体が `std::int64_t` に収まる整数型にします。負の座標も使用できます。`std::uint64_t` と浮動小数点型の座標は使えません。

半径 `radius` には非負の `std::int64_t` を指定します。半径0で対象になるのは座標が一致する組だけです。

負の半径を渡すと、点が0個でも `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` を定義してもこの検査は行います。

## 全件を辞書順で受け取る

```text
template <class Points>
std::vector<std::pair<std::size_t, std::size_t>>
sirkit::geo::radius_pairs(const Points &points, std::int64_t radius);
```

添字対 $(i,j)$ を $i<j$ となる向きで1回ずつ返します。結果は $i$ の昇順で、$i$ が同じなら $j$ の昇順です。条件を満たす組がなければ空のベクタを返します。

## 1組ずつ処理する

```text
template <class Points, class Visit>
bool sirkit::geo::for_each_radius_pair(
    const Points &points, std::int64_t radius, Visit &&visit);
```

各組について `visit(i, j)` を呼び出します。`i` と `j` は `std::size_t` で、常に $i<j$ です。組の列挙順は未規定です。

- `visit` の戻り値が `void` なら、全件を処理します。
- 戻り値が `bool` なら、`true` で続行し、`false` でその場で打ち切ります。

関数は打ち切った場合に `false` を返します。最後まで列挙した場合と、該当する組がなかった場合は `true` です。`visit` が例外を送出すると列挙はそこで止まり、例外が呼び出し元に伝わります。

例えば、同じ座標の点があるかどうかだけを調べるなら、最初の1組で打ち切れます。

```cpp
const std::vector<std::pair<int, int>> samples{{2, 1}, {7, 3}, {2, 1}};
const auto stop = [](std::size_t, std::size_t) { return false; };
const bool duplicate = !sirkit::geo::for_each_radius_pair(samples, 0, stop);
// duplicate は true
```

## 計算量

点数を $n$、条件を満たす組の総数を $m$ とします。座標は固定長整数で、点数の取得、各点の読み取り、`visit` の呼び出しにそれぞれ定数時間かかるとします。

| 関数 | 時間 | 結果を含む領域 |
| --- | --- | --- |
| `radius_pairs` | $O(n+m+1)$ | $O(n+m+1)$ |
| `for_each_radius_pair` | $O(n+m+1)$ | $O(n+1)$ |

`for_each_radius_pair` の領域には、呼び出し側が `visit` で保存した結果を含めません。全点が同じ位置にあれば、半径0でも $m=n(n-1)/2$ です。結果が多いときは、1組ずつ処理すると出力用の領域を節約できます。

[使用例](../Examples/radius_pairs_example.cpp) ／ [Verify](../Verify/current/submissions/radius_pairs.cpp) ／ [点の型](geometry_point.md) ／ [最近点対](nearest_two_points.md)

[アルゴリズム解説](algorithms/radius_pairs.md)
