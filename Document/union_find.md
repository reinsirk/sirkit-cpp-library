# Union Find

連結成分を結合し、2頂点が同じ成分に属するかを調べます。頂点は`0<=v<n<=INT_MAX`です。

## 過去の状態も必要なとき

- 直前の結合を取り消すときは[巻き戻せる Union Find](rollback_union_find.md)を使います。
- 最新版に辺を追加し、過去の連結性や初めて連結になった時刻を調べるときは[部分永続 Union Find](partially_persistent_union_find.md)を使います。
- 任意の時点から別の結合を試すときは[完全永続 Union Find](persistent_union_find.md)を使います。

## API

### UnionFind

```text
explicit UnionFind(std::size_t n = 0);
```

n頂点を独立な成分として構築します。

**制約:** n<=INT_MAX。

**計算量:** O(n+1)時間・領域。

### `root` / `leader`

```text
int root(int i);
int leader(int i);
```

頂点iの代表を返します。

**制約:** 頂点番号は0以上n未満。

**計算量:** 償却O(α(n+1))、1回の最悪O(log(n+1))。

### `merge` / `unite`

```text
bool merge(int a, int b);
bool unite(int a, int b);
template <class OnMerge>
bool unite(int a, int b, OnMerge&& on_merge);
```

新規結合が成立したときだけ `true` を返します。コールバックを渡すと、結合直前に `on_merge(残る代表, 吸収する代表)` を1回呼びます。成分ごとに値を持たせる場合は、残る代表の位置へ併合後の値を書き、`root(v)` で値の位置を引けます。コールバックが例外を送出すると成分は結合されません。

**制約:** 頂点番号は0以上n未満。コールバック中に同じUnion Findの結合・初期化などを行わないでください。コールバックが外部の値に加えた変更は呼び出し側で管理します。

**計算量:** 償却O(α(n+1))、1回の最悪O(log(n+1))。コールバックの実行時間は別です。

### `same` / `issame`

```text
bool same(int a, int b);
bool issame(int a, int b);
```

同じ成分ならtrueを返します。

**制約:** 頂点番号は0以上n未満。

**計算量:** 償却O(α(n+1))、1回の最悪O(log(n+1))。

### size

```text
int size(int i);
int size() const noexcept;
```

引数付きは所属成分の頂点数、引数なしは全頂点数を返します。

**制約:** 引数付きは頂点番号は0以上n未満。

**計算量:** 引数付きは償却O(α(n+1))、1回の最悪O(log(n+1))。 引数なしはO(1)。

### empty

```text
bool empty() const noexcept;
```

頂点数が0ならtrueを返します。

**制約:** 追加の制約はありません。

**計算量:** O(1)。

### component_count

```text
int component_count() const noexcept;
```

成分数を返します。

**制約:** 追加の制約はありません。

**計算量:** O(1)。

### groups

```text
std::vector<std::vector<int>> groups();
```

代表番号順の成分一覧を返し、各成分内の頂点は昇順です。

**制約:** 追加の制約はありません。

**計算量:** 償却O(1+n α(n+1))時間・O(n+1)追加領域。

### reset

```text
void reset(std::size_t n);
void reset();
```

引数を渡すと指定した頂点数で、引数を省略すると現在の頂点数で初期化します。各頂点を独立した成分に戻し、確保済みの容量を再利用します。

**制約:** 新頂点数m<=INT_MAX。

**計算量:** 旧長n・新長mにO(n+m+1)。

### clear

```text
void clear() noexcept;
```

空に戻し、確保済み容量を保持します。

**制約:** 追加の制約はありません。

**計算量:** O(n+1)の上界。

### swap

```text
void swap(UnionFind& other) noexcept;
void swap(UnionFind& left, UnionFind& right) noexcept;
```

内容を交換します。

**制約:** 追加の制約はありません。

**計算量:** O(1)。


代表は最小頂点とは限りません。同じサイズの結合では第1引数の代表を残し、`groups`は代表番号順、各成分内は頂点番号順です。

```cpp
UnionFind uf(3);
std::vector sums{3, 5, 7};
auto add = [&](int root, int absorbed) { sums[root] += sums[absorbed]; };
uf.unite(0, 1, add);
uf.unite(1, 2, add);
assert(sums[uf.root(2)] == 15);
```

## 計算量

nは頂点数、Cは確保済み容量です。`root`・`leader`・結合・同一成分判定・`size(v)`は償却O(α(n+1))、1回の最悪はO(log(n+1))。構築・コピーはO(n+1)、`groups`は償却O(1+n α(n+1))時間・O(n+1)追加領域です。

引数なし`size`・`empty`・`component_count`・`swap`・ムーブ構築はO(1)。`reset(m)`・コピー代入は旧長nと新長mに対しO(n+m+1)、`clear`・ムーブ代入はO(n+1)の上界です。保持領域はO(C+1)。

## 所有・検査

コピーは独立し、ムーブ元は空です。`reset`・コピー代入の確保失敗では連結状態と成分数を保ちます。`groups`の失敗では経路圧縮が残る場合がありますが、連結成分・代表・サイズは保ちます。照会でも内部の経路圧縮を行います。

範囲外の頂点は既定で`out_of_range`です。`SKIP_RUNTIME_CHECKS`で頂点検査を省きますが、頂点数・容量の上限は維持します。

[完全な使用例](../Examples/union_find_example.cpp)

[アルゴリズム解説](algorithms/union_find.md)
