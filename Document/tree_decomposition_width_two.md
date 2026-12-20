# 木分解（幅2以下）

無向グラフの頂点を最大3個ずつ「袋」に入れ、袋を木の形につなぎます。各辺の両端を一緒に含む袋が少なくとも一つあり、各頂点を含む袋は木の中でひとつながりです。

```cpp
const std::array edges{std::pair{0, 1}, std::pair{1, 2}, std::pair{2, 0}};
const auto result = sirkit::tree_decomposition_width_two(3, edges);
// 三角形では3頂点を同時に含む袋が必要。result->width は 2。
if (result) {
    for (const auto &bag : result->bags) {
        for (int j = 0; j < bag.size; ++j) {
            std::cout << bag.vertices[j] << ' ';  // 元のグラフの頂点番号
        }
        std::cout << '\n';
    }
}
```

## `tree_decomposition_width_two`

```text
std::optional<WidthTwoTreeDecomposition> tree_decomposition_width_two(
    int n, std::span<const std::pair<int, int>> edges);
```

`n` は頂点数、`edges` の各要素は無向辺の両端です。頂点番号は 0 以上 `n` 未満です。自己辺や多重辺があっても構いません。実行時検査が有効なら、負の頂点数には `std::length_error`、範囲外の頂点番号には `std::out_of_range` を送出します。

幅2以下で分解できなければ `std::nullopt` を返します。成功時は次の3つを使えます。

- `bags` は `n` 個の袋です。各袋の頂点は `vertices` の先頭 `size` 個です。
- `tree_edges` は袋を結ぶ木の辺です。両端は `bags` の添字で、0から始まります。元のグラフが非連結でも袋は1本の木にまとめます。
- `width` は最大の袋の頂点数から1を引いた値です。頂点数が0なら `bags` と `tree_edges` は空で、`width` は0です。

入力の辺数を $m$ とすると、自己辺や多重辺を含めて最悪 $O(n+m)$ 時間、$O(n+m)$ 領域です。

[使用例](../Examples/tree_decomposition_width_two_example.cpp) ／ [Verify](../Verify/current/submissions/tree_decomposition_width_2.cpp)

[アルゴリズム解説](algorithms/tree_decomposition_width_two.md)
