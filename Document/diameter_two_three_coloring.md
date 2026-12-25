# 直径2以下のグラフの3彩色

どの2頂点も辺を2本以内たどれば行き来できる無向グラフで、隣り合う頂点を異なる色に塗ります。使える色は0、1、2です。頂点ごとに色を制限することもできます。

```cpp
const std::vector<std::pair<int, int>> edges{{0, 1}, {1, 2}, {2, 0}};
const auto any = sirkit::three_coloring_diameter_two(3, edges);

// 頂点0は色2、頂点1は色0か2、頂点2はどの色も使える。
const std::array allowed{0b100, 0b101, 0b111};
const auto colors = sirkit::three_coloring_diameter_two(3, edges, allowed);
// 三角形なので *colors は {2, 0, 1} に決まる。
```

## `three_coloring_diameter_two`

```text
std::optional<std::vector<int>> three_coloring_diameter_two(
    int n, std::span<const std::pair<int, int>> edges, std::span<const int> allowed = {});
```

- `n` は頂点数です。`edges` に無向辺の両端を0始まりの番号で渡します。
- `allowed` を省略するか空の列を渡すと、全頂点に全色を使えます。指定するときは長さを `n` とし、頂点 `v` で色 `c` を許すなら `allowed[v]` のビット `1 << c` を立てます。値は0以上7以下で、0はどの色も使えない指定です。
- 条件に合う彩色があれば、頂点番号順に並べた色の列を1つ返します。空グラフなら空の列です。彩色できなければ `std::nullopt` を返します。

**制約**

`0 <= n <= INT_MAX / 2` です。平行辺を許します。自己辺があれば彩色できません。直径2以下は呼び出し側で保証してください。直径を使う段階まで進んだ場合に限り、条件を満たさなければ `std::invalid_argument` を送出します。

頂点数が範囲外なら `std::length_error` を送出します。入力検査が有効なとき、頂点番号が範囲外なら `std::out_of_range`、`allowed` の長さや値が不正なら `std::invalid_argument` を送出します。

**計算量**

辺数を $m$、$L=\log_2(n+2)$ とすると、最悪 $(n+m+1)2^{O(L^3)}$ 時間、$O(nL^2+m+1)$ 領域です。最初から各頂点の候補が2色以下なら、[2-SAT](two_sat.md) まで含めて $O(n+m+1)$ 時間・領域です。3色とも残る頂点が多い場合、最悪の計算量は大きくなります。

[使用例](../Examples/diameter_two_three_coloring_example.cpp) ／ [全探索との照合](../Verify/current/tests/diameter_two_three_coloring_reference_test.cpp) ／ [最小色数を求める場合](chromatic_number.md)

[アルゴリズム解説](algorithms/diameter_two_three_coloring.md)
