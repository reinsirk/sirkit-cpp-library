# 木上の最近接マーク頂点

木の頂点のマークを切り替えながら、指定した頂点から最も近いマーク済み頂点と、そこまでの辺数を求めます。たとえば木の形をした道路網で、営業中の施設にマークを付けておけば、開店・閉店のたびに最寄りの施設を調べられます。[本体](../Graph/Tree_Nearest_Marked.cpp)

## 使用例

頂点 0 から頂点 1 と 2 に辺が伸びる木を考えます。同じ距離なら、頂点番号が小さい方を返します。

```cpp
sirkit::TreeNearestMarked tree({{1, 2}, {0}, {0}});
tree.set_marked(2);
tree.set_marked(1);
auto a = tree.nearest(0);   // vertex = 1, distance = 1
tree.toggle(1);             // 頂点 1 のマークを解除
auto b = tree.nearest(1);   // vertex = 2, distance = 2
tree.set_marked(2, false);
auto c = tree.nearest(0);   // マークが残っていないので std::nullopt
```

## 木を渡す

```text
explicit TreeNearestMarked(const Graph &graph);
```

`Graph` は `std::vector<std::vector<int>>` です。頂点数は $2^{31}-1$ 以下、頂点番号は 0 始まりです。各無向辺 $(u,v)$ について `graph[u]` に `v`、`graph[v]` に `u` を 1 回ずつ入れます。自己辺や多重辺がなく、すべての頂点がつながる木を渡してください。空の木も構築できます。

初めは全頂点が未マークです。構築後に元の隣接リストを変更しても結果は変わりません。コピーした木のマークも互いに独立です。頂点数 $n$ に対して構築とコピーにそれぞれ $O(1+n)$ 時間・領域を使います。

## マークの操作と照会

```text
void set_marked(int v, bool marked = true);
bool toggle(int v);
bool marked(int v) const;
std::size_t size() const noexcept;
std::optional<Result> nearest(int v) const;
```

頂点を指定する操作では `0 <= v < tree.size()` を満たす番号を渡します。

| 操作 | 内容 | 最悪時間 |
| --- | --- | --- |
| `set_marked(v, marked = true)` | `true` でマークを付け、`false` で解除する。すでに指定の状態ならそのまま。 | $O(\log(n+1))$ |
| `toggle(v)` | マークを反転し、反転後の状態を `bool` で返す。 | $O(\log(n+1))$ |
| `nearest(v)` | `v` から最も近いマーク済み頂点を探す。 | $O(\log(n+1))$ |
| `marked(v)` | マーク済みなら `true`。 | $O(1)$ |
| `size()` | 頂点数を `std::size_t` で返す。 | $O(1)$ |

`nearest(v)` の戻り値は `std::optional<Result>` です。マークが 1 つもなければ `std::nullopt` です。値があるときは `result->vertex` で頂点番号、`result->distance` で経路の辺数を得られます。どちらも `int` 型で、`v` 自身がマーク済みなら `Result{v, 0}` が入ります。

[使用例](../Examples/tree_nearest_marked_example.cpp)・[yukicoder Verify](../Verify/current/submissions/tree_nearest_marked.cpp)

[アルゴリズム解説](algorithms/tree_nearest_marked.md)
