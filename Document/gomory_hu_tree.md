# Gomory–Hu木

[Gomory_Hu_Tree.cpp](../Graph/Gomory_Hu_Tree.cpp) は無向グラフの2頂点を切り離すために必要な辺容量の合計を最小化します。最小カットを表す木を一度作れば、頂点対ごとに最大流を解く必要はありません。

```cpp
const std::vector<sirkit::GomoryHuEdge> edges{{0, 1, 2}, {1, 2, 2}, {2, 0, 2}, {2, 3}};
const sirkit::GomoryHuTree tree(5, edges);
const auto cut = tree.min_cut(1, 3).value();
// cut.value == 1
// tree.cut_side(cut.edge_id) の頂点は3だけ
// tree.min_cut(0, 1)->value == 4
// tree.min_cut(0, 4)->value == 0
```

## `GomoryHuTree`

```text
struct GomoryHuEdge {
    int from, to;
    std::int64_t weight = 1;
};
GomoryHuTree(int n, std::span<const GomoryHuEdge> edges);
```

頂点数は $n\ge 0$、辺数を $m$ とします。両端は `[0,n)` の頂点番号で、`weight` は非負の容量です。平行辺は別々に数え、自己ループと容量0の辺は無視します。入力の辺は構築後に破棄できます。

正の容量を持つ辺だけを残し、連結成分ごとに処理します。木、閉路、2頂点間の平行辺だけからなる成分は[最大流](max_flow.md)の計算が不要です。その他の成分が32頂点以上なら、関節点で分けて次数2の頂点が続く部分を縮約します。縮約後に同じ両端を結ぶ辺は容量を合計し、最大流の計算に使う辺数を減らします。最大流の計算回数は処理する各部分グラフの頂点数を $k$ として高々 $k-1$ 回です。

最大流の回数は全体で高々 $\max(0,n-1)$ 回です。最大流以外の処理は $O(1+n(n+m))$ 時間で、構築時に $O(1+n\log(n+1)+m)$ 領域を使います。正容量の各成分が木か閉路なら構築時間は $O(1+n\log(n+1)+m)$ です。

- 頂点数が負なら `std::length_error`、端点が範囲外なら `std::out_of_range`、負容量なら `std::invalid_argument` を送出します。
- 最大流に渡す部分グラフで、平行辺をまとめる前の無向辺が `INT_MAX` 本を超えると `std::length_error` を送出します。
- どれかの頂点対の最小カット値が `INT64_MAX` を超えると `std::overflow_error` を送出します。入力容量の総和がこの上限を超えても、各最小カット値が収まれば計算できます。
- `SKIP_RUNTIME_CHECKS` を定義すると、頂点番号・辺番号・負容量の検査を省きます。

## `size` と `edges`

```text
int size() const noexcept;
std::span<const GomoryHuEdge> edges() const noexcept;
```

頂点数と木の辺の一覧を、それぞれ $O(1)$ 時間で取得できます。空グラフでは辺も空です。それ以外では根は頂点0で、辺番号 $i$ は子 $i+1$ から親に向く辺を表します。辺番号は入力順とは独立です。

辺の重みは両端の最小カット値です。別々の連結成分をつなぐ辺の重みは0です。

## `min_cut`

```text
struct GomoryHuCut {
    std::int64_t value;
    int edge_id;
};
std::optional<GomoryHuCut> min_cut(int u, int v) const;
```

頂点 $u,v$ を分ける最小カット値 `value` と、切る木の辺番号 `edge_id` を $O(\log(n+1))$ 時間で返します。木のパスで最も軽い辺が複数あれば、そのうち番号が最小の辺を選びます。

$u=v$ なら `std::nullopt` を返します。頂点番号が範囲外なら `std::out_of_range` を送出します。

## `cut_side`

```text
std::span<const int> cut_side(int edge_id) const;
```

木から指定した辺を外したときに `from` を含む側の頂点を返します。問い合わせの第1引数がこの側に入るとは限りません。元のグラフで両側をまたぐ辺が最小カットを構成します。

取得は $O(1)$ 時間で、列挙には返した頂点数に比例する時間がかかります。`edges()` の範囲外の番号には `std::out_of_range` を送出します。

## コピーと移動

```text
GomoryHuTree(const GomoryHuTree &);
GomoryHuTree(GomoryHuTree &&other) noexcept;
GomoryHuTree &operator=(GomoryHuTree other) noexcept;
```

コピーは独立した木を $O(1+n\log(n+1))$ 時間・領域で作ります。移動構築の計算量は $O(1)$ で、移動元は空です。代入には元の領域を破棄する費用も加わります。`edges()` と `cut_side()` の返す `span` は所有する木の破棄・代入・移動まで有効です。

## 最小カット値ごとに頂点対を数える

[使用例](../Examples/gomory_hu_tree_example.cpp) では [Bottleneck_Pair_Histogram.cpp](../Graph/Bottleneck_Pair_Histogram.cpp) も読み込み、木の辺を `BottleneckEdge` に変換して [`bottleneck_pair_histogram`](bottleneck_pair_histogram.md) に渡しています。`maximin_pairs` が、その重みに等しい最小カット値を持つ順序なし頂点対の個数です。木の構築後、$O(1+n\log(n+1))$ 時間・$O(1+n)$ 領域で求められます。

[値のVerify](../Verify/current/submissions/gomory_hu_tree.cpp) ／ [全点対と分割の検証](../Verify/current/tests/gomory_hu_tree_reference_test.cpp) ／ [同梱の点二重連結成分](low_link.md)

[アルゴリズム解説](algorithms/gomory_hu_tree.md)
