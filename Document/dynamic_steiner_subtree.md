# 木上の動的 Steiner 部分木

木の頂点にマークを付けたり、外したりしながら、マークした頂点をすべて結ぶのに必要な頂点数を求めます。照会ごとに根を選び、その根から見た部分木に対象を絞れます。[本体](../Graph/Dynamic_Steiner_Subtree.cpp)

## 構築

```text
DynamicSteinerSubtree(int n, std::span<const std::pair<int, int>> edges, int root = 0);
```

頂点番号が $0$ から $n-1$ までの無向木を渡します。各辺は端点の組で 1 回ずつ指定してください。構築時の根 `root` は内部の頂点順を決めます。どの頂点を選んでも照会結果は同じです。構築後は辺の配列を破棄できます。

最初はすべての頂点が未マークです。$n=0$ なら辺の列を空にして、根は既定値のままにしてください。

$B=\lceil n/32\rceil$ とすると、構築時間と使用領域はともに $O(1+n+B\log(B+1))$ です。コピーには $O(n+1)$ 時間かかり、コピー後のマークは互いに独立です。ムーブ構築は $O(1)$ 時間で、移動元は空になります。

## マークの更新と参照

```text
void set_marked(int v, bool marked = true);
bool toggle(int v);
bool marked(int v) const;
std::size_t size() const noexcept;
```

`set_marked(v)` でマークを付け、`set_marked(v, false)` で外します。同じ状態を指定しても結果は変わりません。`toggle(v)` は状態を反転し、反転後にマークがあれば `true` を返します。どちらも $O(\log(n+1))$ 時間です。

`marked(v)` はマークの有無を、`size()` は木全体の頂点数を返します。どちらも $O(1)$ 時間です。

## 最小連結部分木の頂点数

```text
int steiner_vertices() const;
int steiner_vertices(int v, int root) const;
```

`steiner_vertices()` はマークした全頂点を対象に、$O(1)$ 時間で答えます。

`steiner_vertices(v, root)` は `root` を根としたときの `v` とその子孫に対象を絞ります。`v == root` なら木全体が対象です。照会には $O(\log(n+1))$ 時間かかります。指定した根は次の照会に影響しません。

どちらの関数も、対象となるマークがなければ $0$、1 個なら $1$ を返します。複数あるときはマークした頂点に加えて、それらを結ぶ道の途中にある頂点も数えます。

## 入力の検査

通常版で入力に誤りがあると、次の例外を送出します。

- 頂点番号が範囲外なら `std::out_of_range`
- 閉路や多重辺がある場合やグラフが非連結の場合は `std::invalid_argument`

`SKIP_RUNTIME_CHECKS` を定義すると、これらの検査を省きます。頂点数が負のときは常に `std::length_error` を送出します。

## 使用例

```cpp
const std::array edges{std::pair{0, 1}, std::pair{1, 2}};
sirkit::DynamicSteinerSubtree tree(3, edges);
tree.set_marked(0);
tree.set_marked(2);
const int whole = tree.steiner_vertices();       // 3
const int left = tree.steiner_vertices(1, 2);    // 1
```

両端を結ぶには中央の頂点 1 も必要です。頂点 2 を根にすると、頂点 1 の部分木でマークが付いているのは頂点 0 だけです。この場合は頂点 1 を数えません。

[使用例](../Examples/dynamic_steiner_subtree_example.cpp)・[yukicoder Verify](../Verify/current/submissions/dynamic_steiner_subtree.cpp)

[アルゴリズム解説](algorithms/dynamic_steiner_subtree.md)
