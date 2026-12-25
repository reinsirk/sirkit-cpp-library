# 部分永続 Union Find

辺を追加するたびに、過去の連結成分を参照できます。2 頂点が初めて連結になった版や、どちらか一方から到達できる頂点が初めて `k` 個以上になった版を調べられます。

```cpp
sirkit::PartiallyPersistentUnionFind uf(6);
uf.unite(0, 1); // 版 1
uf.unite(1, 0); // すでに連結。版は 1 のまま
uf.unite(2, 3); // 版 2
uf.unite(1, 2); // 版 3
auto t = uf.first_union_size_at_least(0, 3, 4); // 版 2 で {0, 1} と {2, 3}
auto u = uf.first_connected(0, 3);              // 版 3 で初めて連結
int s = uf.union_size(0, 3, 3);                 // 4。連結後は 1 成分だけ数える
```

[原本](../DataStructure/Partially_Persistent_Union_Find.cpp)には次の 2 型が入っています。いずれも最新版にだけ結合を追加できます。

- `sirkit::PartiallyPersistentUnionFind` は過去の成分サイズも記録します。
- `sirkit::PartiallyPersistentConnectivity` は過去の連結性と代表を調べられます。成分サイズは最新版だけでよいときにメモリを節約できます。

保存した版から別の履歴を作る場合は[完全永続版](persistent_union_find.md)、直前の結合を取り消す場合は[巻き戻せる版](rollback_union_find.md)を使います。

## 両方で使える操作

### 構築

```text
explicit PartiallyPersistentUnionFind(std::size_t n = 0);
explicit PartiallyPersistentConnectivity(std::size_t n = 0);
```

頂点数 `n` は `INT_MAX` 以下、頂点番号は `0` 以上 `n` 未満です。最初は各頂点が単独の成分です。構築は $O(n+1)$ 時間、全履歴を含めて $O(n+1)$ 領域です。

以下では `PartiallyPersistentUnionFind::Version` または `PartiallyPersistentConnectivity::Version` を `Version` と略記します。どちらも `int` です。版を指定する引数 `t` には、同じオブジェクトでの `0` から `version()` までの整数を渡してください。省略時は最新版を使います。

### version

```text
Version version() const noexcept;
```

最新の版番号を $O(1)$ 時間で返します。初期版は `0` です。結合に成功したときだけ 1 増えます。**辺の入力順と版番号は異なる場合があります。** 元の辺番号が必要なら、[使用例](../Examples/partially_persistent_union_find_example.cpp)のように成功したときだけ辺番号を配列に追加します。

### size と empty

```text
int size() const noexcept;
bool empty() const noexcept;
```

全頂点数と、頂点が 1 つもないかをそれぞれ $O(1)$ 時間で返します。

### component_count

```text
int component_count() const noexcept;
int component_count(Version t) const;
```

指定した版の連結成分数を $O(1)$ 時間で返します。

### unite と merge

```text
bool unite(int a, int b);
bool merge(int a, int b);
template<class OnMerge> bool unite(int a, int b, OnMerge&& on_merge);
```

頂点 `a` と `b` の成分を結合すると `true` を返します。すでに同じ成分なら `false` を返し、版は変わりません。`merge` は 2 引数の `unite` と同じです。

`on_merge(keep, lose)` は結合する直前に 1 回呼び出されます。引数は残る代表と吸収される代表です。大きい成分を残し、同じ大きさなら `a` 側を残します。次の例では、残る代表に成分全体の重みを持たせます。

```cpp
sirkit::PartiallyPersistentConnectivity uf(3);
std::vector<int> weight{5, 7, 11};
uf.unite(1, 0, [&](int keep, int lose) { weight[keep] += weight[lose]; });
int sum = weight[uf.root(0)]; // 12
```

コールバックから同じオブジェクトを更新しないでください。例外が出たときは結合せず、版番号も保ちます。`weight` など呼び出し側の変更は取り消しません。

コールバックの実行時間を除き、サイズ履歴を保存する型は償却 $O(\log(n+1))$、連結性だけの型は最悪 $O(\log(n+1))$ 時間です。

### root と leader

```text
int root(int v) const;
int root(int v, Version t) const;
int leader(int v) const;
int leader(int v, Version t) const;
```

頂点 `v` の成分の代表を返します。最悪 $O(\log(n+1))$ 時間です。

### same と issame

```text
bool same(int a, int b) const;
bool same(int a, int b, Version t) const;
bool issame(int a, int b) const;
bool issame(int a, int b, Version t) const;
```

指定した版で頂点 `a` と `b` が同じ成分かを返します。最悪 $O(\log(n+1))$ 時間です。

### size に頂点を渡す

```text
int size(int v) const;
```

最新版で頂点 `v` が属する成分の頂点数を返します。最悪 $O(\log(n+1))$ 時間です。

### union_size

```text
int union_size(int a, int b) const;
```

最新版で `a` または `b` から到達できる頂点の総数を返します。出発点も含め、同じ頂点は 1 回だけ数えます。最悪 $O(\log(n+1))$ 時間です。

### first_connected

```text
std::optional<Version> first_connected(int a, int b) const;
```

初めて同じ成分になった版を返します。同じ頂点なら `0`、まだ別の成分なら `std::nullopt` です。最悪 $O(\log(n+1))$ 時間です。

### groups

```text
std::vector<std::vector<int>> groups() const;
std::vector<std::vector<int>> groups(Version t) const;
```

成分を最小頂点の昇順に並べ、各成分の頂点も昇順にして返します。$O(n+1)$ 時間・領域です。

## PartiallyPersistentUnionFind だけで使える操作

### 過去の size と union_size

```text
int size(int v, Version t) const;
int union_size(int a, int b, Version t) const;
```

それぞれ、版 `t` での `v` の成分の頂点数と、`a` と `b` の成分の和集合の頂点数です。どちらも最悪 $O(\log(n+1))$ 時間です。

### singleton_count

```text
int singleton_count() const;
int singleton_count(Version t) const;
```

頂点が 1 つだけの成分数を $O(1)$ 時間で返します。

### first_size_at_least

```text
std::optional<Version> first_size_at_least(int v, int k) const;
```

`v` の成分の頂点数が初めて `k` 以上になった版を返します。`k <= 1` なら `0`、最新版でも足りなければ `std::nullopt` です。最悪 $O(\log(n+1))$ 時間です。

### first_union_size_at_least

```text
std::optional<Version> first_union_size_at_least(int a, int b, int k) const;
```

`union_size(a,b,t) >= k` を満たす最小の版 `t` を返します。2 頂点が連結になる前に条件を満たす場合もあります。初めから条件を満たす場合は `0`、最新版でも足りなければ `std::nullopt` です。`k` は負でも指定できます。最悪 $O(\log(n+1))$ 時間です。

## 制約と所有権

`groups` 以外の照会の追加領域は $O(1)$ です。頂点数が上限を超えると `std::length_error`、検査が有効なときに頂点や版が範囲外なら `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義しても正しい頂点と版を渡してください。

コピーは履歴を複製し、以後の更新は互いに独立です。移動元は頂点数 0、版番号 0 になります。

[AGC002 D の検証コード](../Verify/current/submissions/partially_persistent_union_find_stamp_rally.cpp)・[yukicoder No.2295 の検証コード](../Verify/current/submissions/partially_persistent_union_find_path_query.cpp)・[参照テスト](../Verify/current/tests/partially_persistent_union_find_reference_test.cpp)

[アルゴリズム解説](algorithms/partially_persistent_union_find.md)
