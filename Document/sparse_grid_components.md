# 障害物が少ない格子の連結成分

[Sparse_Grid_Components.cpp](../Graph/Sparse_Grid_Components.cpp) は、障害物を置いた長方形の格子で、空きマスを行き来できる範囲ごとに分けます。盤面全体を配列にできない大きさでも、障害物の数に応じた領域で、2点間の移動の可否や各成分の面積が分かります。

```cpp
using Grid = sirkit::SparseGridComponents;
const std::vector<Grid::Cell> walls{{0, 1}, {1, 0}};
const Grid grid(3, 4, walls);
auto count = grid.component_count();               // 2
bool ok = grid.same(0, 0, 2, 3);                   // false
auto area = grid.component_size(grid.component(2, 3)); // 9
```

左上のマスは右と下をふさがれています。斜め移動を許す `Grid(3, 4, walls, true)` なら、左上から右下へ移動でき、空きマス10個がすべて同じ成分に入ります。

## 格子を作る

`SparseGridComponents(height, width, obstacles = {}, diagonal = false)` に高さ、幅、障害物の列、斜め移動を許すかどうかを渡します。高さと幅は0以上の `int` です。いずれかが0なら、障害物を置けず、成分数は0です。引数をすべて省略すると縦横0の格子になります。

`obstacles` は `std::vector<Cell>` です。`Cell{row, column}` の行と列は左上を原点とする0始まりの `int` で、重複しても構いません。移動できるのは、既定では上下左右、`diagonal = true` では斜めも含めた8方向です。隣り合う2マスが空いていれば、その周りに障害物があっても移動できます。

構築後に障害物を変更する操作はありません。コピーは独立し、ムーブ元は縦横0の格子に戻ります。

## 成分を調べる

| 呼び出し | 戻り値 |
| --- | --- |
| `height()`、`width()` | 高さと幅をそれぞれ `int` で返します。 |
| `component_count()` | 空きマスの連結成分数を `int` で返します。 |
| `component(row, column)` | 成分番号を `int` で返します。障害物なら `-1` です。 |
| `same(r1, c1, r2, c2)` | 両方が空きマスで同じ成分に属するときに限り `true` です。 |
| `component_size(id)` | 成分番号 `id` の空きマス数を `std::int64_t` で返します。 |

成分番号は上の行から順に、各行では左から右に見て、最初に現れた成分から0、1、…と振ります。`component_size` に渡せる番号は0以上 `component_count()` 未満です。

## 制約と計算量

負の高さや幅には `std::invalid_argument`、範囲外の座標や成分番号には `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義したときは呼び出し側でこれらの条件を満たしてください。重複を含む障害物の入力数 $k$ が `(INT_MAX - 1) / 3` を超えると、設定にかかわらず `std::length_error` を送出します。

構築には $O((k+1)\alpha(k+1))$ 時間と $O(k+1)$ 領域を使います。$\alpha$ は逆アッカーマン関数です。`component` と `same` は $O(\log(k+2))$ 時間、その他の照会は $O(1)$ 時間です。

[使用例](../Examples/sparse_grid_components_example.cpp) ／ [Verify](../Verify/current/submissions/sparse_grid_components.cpp)

[アルゴリズム解説](algorithms/sparse_grid_components.md)
