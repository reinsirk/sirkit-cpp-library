# FunctionalGraph

[Functional_Graph.cpp](../Graph/Functional_Graph.cpp) の `sirkit::FunctionalGraph` は、各頂点の行き先が1つずつ決まった有向グラフを扱います。何歩か進んだ先や、ある頂点に初めて着くまでの歩数を求められます。

```cpp
const std::vector<int> next{2, 0, 3, 2};
sirkit::FunctionalGraph graph(next);
const auto v = graph.kth_successor(1, 1000000000000000000ULL); // 2
const auto all = graph.kth_successors(2);                      // {3, 2, 2, 3}
const auto d = graph.distance(1, 3);                           // 3
const bool back = graph.reachable(3, 0);                       // false
```

頂点1からは $1 \to 0 \to 2 \to 3 \to 2 \to \dots$ と進みます。頂点2と3を繰り返すようになると、頂点0へは戻れません。同じ歩数で全ての始点を調べるときは `kth_successors` が使えます。

以下では頂点数を $n$ とします。有効な頂点番号は0以上 $n$ 未満の整数です。

## FunctionalGraph

```text
FunctionalGraph();
explicit FunctionalGraph(std::span<const int> successors);
FunctionalGraph(const FunctionalGraph &);
FunctionalGraph(FunctionalGraph &&other) noexcept;
```

引数なしなら空のグラフを作ります。配列を渡したとき、頂点 `v` の行き先は `successors[v]` です。グラフは配列の内容をコピーし、構築後は元の配列を参照しません。

頂点数 $n$ が `int` の上限を超えない範囲で、各行き先に有効な頂点番号を指定します。空の配列、自分自身への辺、複数の周期も扱えます。

空の構築とムーブは $O(1)$ 時間です。配列からの構築とコピーには、最悪で $O(1+n\log(n+1))$ の時間と領域を使います。各周期頂点に流れ込む木がそれぞれ1本の鎖なら、どちらも $O(n+1)$ です。

## build

```text
void build(std::span<const int> successors);
```

行き先の配列から再構築します。入力の条件はコンストラクタと同じです。自身の `successors()` を入力にしても構いません。

新しい状態の構築には最悪 $O(1+n\log(n+1))$ の時間と領域を使います。これに古い状態を破棄する時間が加わります。

## kth_successor

```text
int kth_successor(int v, std::uint64_t k) const;
```

頂点 `v` から `k` 歩進んだ先を返します。0歩なら `v` 自身です。

`v` に有効な頂点番号を指定します。`k` は `std::uint64_t` の全範囲で指定できます。時間は最悪 $O(\log(n+1))$、追加領域は $O(1)$ です。到着点が周期上にある場合は $O(1)$ 時間です。

## kth_successors

```text
std::vector<int> kth_successors(std::uint64_t k) const;
```

全ての頂点から一斉に `k` 歩進んだ先を、始点の番号順に返します。結果の `v` 番目は `kth_successor(v, k)` と同じです。空のグラフなら空の配列を返します。

`k` は `std::uint64_t` の全範囲で指定できます。構築後の時間と結果を含む追加領域は、ともに $O(n+1)$ です。

## distance

```text
std::int64_t distance(int from, int to) const;
```

`from` から `to` に初めて着くまでの歩数を返します。到達できなければ `-1`、同じ頂点なら `0` です。両方に有効な頂点番号を指定します。時間は $O(1)$ です。

## reachable

```text
bool reachable(int from, int to) const;
```

`from` から `to` に到達できるときに `true` を返します。`distance(from, to) >= 0` と同じ判定です。両方に有効な頂点番号を指定します。時間は $O(1)$ です。

## info

```text
FunctionalGraph::CycleInfo info(int v) const;
```

頂点 `v` からたどり着く周期の情報を返します。`FunctionalGraph::CycleInfo` の各メンバーは `int` です。

- `id` は周期の番号です。
- `entry` は最初に着く周期上の頂点です。
- `depth` は `v` から `entry` までの歩数です。
- `position` は `cycle(id)` の中での `entry` の添字です。
- `length` は周期に含まれる頂点数です。

`v` に有効な頂点番号を指定します。時間は $O(1)$ です。

## cycle

```text
std::span<const int> cycle(int id) const;
```

周期上の頂点を辺の向きに並べた読み取り専用の `span` を返します。最後の頂点からは最初の頂点へ戻ります。どの順に周期へ番号を付けるか、各周期のどの頂点を先頭にするかは未規定です。

`id` には0以上 `cycle_count()` 未満の整数を指定します。時間は $O(1)$ です。

## successor

```text
int successor(int v) const;
```

頂点 `v` から1歩進んだ先を返します。`v` に有効な頂点番号を指定します。時間は $O(1)$ です。

## successors

```text
std::span<const int> successors() const noexcept;
```

各頂点の行き先を始点の番号順に並べた読み取り専用の `span` を返します。空のグラフでも呼び出せます。時間は $O(1)$ です。

## on_cycle

```text
bool on_cycle(int v) const;
```

頂点 `v` が周期上にあれば `true` を返します。このとき `info(v).depth` は0、`info(v).entry` は `v` です。`v` に有効な頂点番号を指定します。時間は $O(1)$ です。

## cycle_count

```text
int cycle_count() const noexcept;
```

周期の個数を返します。空のグラフでは0です。時間は $O(1)$ です。

## component_size

```text
int component_size(int v) const;
```

辺の向きを無視して `v` とつながっている頂点の総数を、`v` 自身も含めて返します。周期に入る前の頂点も集計の対象です。`v` に有効な頂点番号を指定します。時間は $O(1)$ です。

## size

```text
int size() const noexcept;
```

頂点数を返します。空のグラフでは0です。時間は $O(1)$ です。

## empty

```text
bool empty() const noexcept;
```

頂点数が0なら `true` を返します。時間は $O(1)$ です。

## clear

```text
void clear() noexcept;
```

グラフを空に戻します。空の状態でも呼び出せます。保持するデータの破棄にかかる時間は最悪で $O(1+n\log(n+1))$ です。確保済みの領域が残る場合があります。

## swap

```text
void swap(FunctionalGraph &other) noexcept;
void swap(FunctionalGraph &a, FunctionalGraph &b) noexcept;
```

2つのグラフの状態を交換します。頂点数が違っても構いません。時間は $O(1)$ です。

## operator=

```text
FunctionalGraph &operator=(const FunctionalGraph &other);
FunctionalGraph &operator=(FunctionalGraph &&other) noexcept;
```

コピーまたはムーブで代入し、代入先への参照を返します。自分自身を代入すると状態を保ちます。

元のグラフの頂点数を $n$ とすると、コピーには最悪 $O(1+n\log(n+1))$ の時間と領域、ムーブには $O(1)$ の時間と追加領域が必要です。どちらも代入先の古い状態を破棄する時間が加わります。

## 所有権と例外

コピーは元のグラフから独立します。別のオブジェクトにムーブすると、ムーブ元は空になり、再利用できます。

`successors()` と `cycle(id)` が返す `span` は、グラフを破棄するか、`build`、`clear`、代入、ムーブ、`swap` が成功するまで使えます。`build` やコピー代入が例外で失敗しても、元の状態と `span` は有効です。

頂点番号、行き先、周期番号が範囲外なら `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると、これらの検査を省きます。範囲内の値を渡すことが前提です。頂点数が `int` の上限を超えた場合は、どちらの設定でも `std::length_error` を送出します。

[使用例](../Examples/functional_graph_example.cpp) ／ [Verify](../Verify/current/submissions/functional_graph.cpp) ／ [AtCoder ABC367 E](https://atcoder.jp/contests/abc367/tasks/abc367_e)

[アルゴリズム解説](algorithms/functional_graph.md)
