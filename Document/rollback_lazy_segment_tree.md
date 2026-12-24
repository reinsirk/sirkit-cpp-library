# ロールバック付き遅延セグメント木

配列に区間更新を試し、必要な集計を済ませてから、更新前に戻せます。例えば、探索木の各枝で値を加算し、子から戻るたびに親の配列を復元できます。照会はすべて `const` で、履歴を増やしません。

[本体](../DataStructure/Rollback_Lazy_Segment_Tree.cpp)・[実行できる使用例](../Examples/rollback_lazy_segment_tree_example.cpp)

## 区間加算を試して元に戻す

```cpp
long long add(long long x, long long y) { return x + y; }
long long zero() { return 0; }
long long apply_add(long long delta, long long sum, std::size_t len) {
    return sum + delta * static_cast<long long>(len);
}

using Tree = sirkit::RollbackLazySegmentTree<long long, long long, add, zero, apply_add, add>;

bool example() {
    const std::vector<long long> values{1, 2, 3, 4};
    Tree tree(values);
    const auto mark = tree.snapshot();
    tree.apply(1, 4, 5);  // 1, 7, 8, 9
    const auto r = tree.max_right(0, [](long long s) { return s <= 8; });   // 2
    const auto l = tree.min_left(4, [](long long s) { return s <= 17; });   // 2
    tree.rollback(mark);  // 1, 2, 3, 4
    tree.apply(2, 6);     // 1, 2, 9, 4
    const auto sum = tree.prod(0, 3);  // 12
    return r == 2 && l == 2 && sum == 12;
}
```

`max_right` で調べると、先頭の 2 項の和は $1+7=8$ です。次の $8$ を足すと上限を超えるので、答えは `2` です。`min_left` は末尾から足すと $8+9=17$ となる区間の左端 `2` を返します。この条件で境界を探すときは各値を非負に保ってください。

## 集約と作用の指定

`RollbackLazySegmentTree<S, F, op, identity, mapping, composition, can_skip>` に、次の型と関数を渡します。

| 引数 | 渡すもの | 区間加算と区間和の例 |
| --- | --- | --- |
| `S` | 区間を集約した値の型 | `long long` |
| `F` | 更新の内容を表す型 | `long long` の加算量 |
| `op(a, b)` | 左区間の値 `a` と右区間の値 `b` を結合する演算。結合則が必要 | `a + b` |
| `identity()` | `op` の単位元 | `0` |
| `mapping(f, s, len)` | 長さ `len` の区間全体に `f` を適用した後の集約値。更新前の集約値が `s` | `s + f * len` |
| `composition(f, g)` | `g` の後に `f` を実行する作用 | `f + g` |
| `can_skip(f, s, len)` | 更新しても区間内の**各要素**が変わらないときだけ `true` を返せる判定。省略可 | `f == 0` |

`mapping` は、区間全体に適用した結果と、左右に分けて適用してから `op` で結合した結果が一致するようにします。例えば代入を表す作用なら、後の代入が優先されるので `composition(f, g)` は `f` です。演算中の値は指定した型に収まるようにしてください。`S` と `F` はコピー構築ができ、ムーブ構築とムーブ代入が例外を投げない型を使います。

## 型と構築

```text
template <class S, class F, auto op, auto identity, auto mapping, auto composition,
          auto can_skip = nullptr>
class RollbackLazySegmentTree;

explicit RollbackLazySegmentTree(std::size_t n = 0);
explicit RollbackLazySegmentTree(std::span<const S> values);
```

長さ `n` を渡すと全要素を `identity()` で初期化します。初期値を指定するには `values` に配列や `std::vector<S>` を渡してください。元の列を保持する必要はありません。

各演算、値のコピー、破棄を定数時間とします。構築は $O(n+1)$ 時間・領域です。長さが内部で表せる上限を超えると `std::length_error` を送出します。履歴の最大長を $H$ とすると、木全体に必要な領域は $O(n+H+1)$ です。コピーは履歴を含めて独立し、ムーブ元は空になります。

以下の `Tree` は、冒頭の例と同じようにテンプレート引数を指定した型です。添字は 0 始まりで、点の指定は $0\le i<n$、区間の指定は $0\le l\le r\le n$ です。入力検査が有効なとき、範囲外の指定には `std::out_of_range` を送出します。

### size / empty

```text
std::size_t size() const noexcept;
bool empty() const noexcept;
```

`size()` は要素数、`empty()` は要素数が 0 かどうかを返します。どちらも $O(1)$ 時間です。

## 更新と集約

### set / apply

```text
void set(std::size_t index, const S& value);
void apply(std::size_t index, const F& action);
void apply(std::size_t left, std::size_t right, const F& action);
```

`set` は 1 点に `value` を代入します。`apply` は 1 点または半開区間 $[\mathrm{left},\mathrm{right})$ の各要素に `action` を適用します。空区間に適用しても記録は増えません。

いずれも償却 $O(\log(n+2))$ 時間で、増える記録は 1 回につき $O(\log(n+2))$ 件です。演算やコピーが例外を投げた場合は更新前の値と履歴位置を保ちます。

### get / prod / all_prod

```text
S get(std::size_t index) const;
S prod(std::size_t left, std::size_t right) const;
S all_prod() const;
```

`get` は 1 点の値、`prod` は半開区間 $[\mathrm{left},\mathrm{right})$ の値を左から順に結合した結果を返します。どちらも $O(\log(n+2))$ 時間です。列全体の集約値は `all_prod()` で $O(1)$ 時間で得られます。空区間の集約値は `identity()` です。

### max_right / min_left

```text
template <class Pred> std::size_t max_right(std::size_t left, Pred&& pred) const;
template <auto Pred> std::size_t max_right(std::size_t left) const;
template <class Pred> std::size_t min_left(std::size_t right, Pred&& pred) const;
template <auto Pred> std::size_t min_left(std::size_t right) const;
```

`max_right(l, pred)` は `pred(prod(l, r))` が真になる最大の `r` を返します。`min_left(r, pred)` は、同じ条件を満たす最小の `l` を返します。固定する端点は 0 以上 `size()` 以下です。判定関数をテンプレート引数に指定する `max_right<Pred>(l)` と `min_left<Pred>(r)` も使えます。判定に定数時間かかるなら、境界の探索は $O(\log(n+2))$ 時間です。

`pred` は同じ集約値に同じ答えを返すものとします。空区間では真で、区間を広げて一度偽になったら真に戻らないことが必要です。検査が有効なとき、`pred(identity())` が偽なら `std::invalid_argument` を送出します。

## 履歴

### snapshot / rollback

```text
using Snapshot = std::size_t;
Tree::Snapshot snapshot() const noexcept;
void rollback(Tree::Snapshot mark);
```

`snapshot()` は現在の履歴位置を $O(1)$ 時間で返します。`rollback(mark)` はその時点の列に戻り、以後の記録を捨てます。破棄する記録を $k$ 件とすると $O(k+1)$ 時間以内です。

`mark` には、この木の現在の履歴上にある保存位置を使ってください。履歴の末尾を超える値や、更新の途中を指す値には `std::out_of_range` を送出します。破棄済みの位置と新しい位置に同じ番号が付くことがあるため、古い位置を再利用した誤りをすべては検出できません。

### clear_history

```text
void clear_history() noexcept;
```

現在の列を次の初期状態とし、記録をすべて捨てます。実行前の保存位置は使えなくなります。現在の履歴長を $h$ として $O(h+1)$ 時間以内です。

[yukicoder の検証コード](../Verify/current/submissions/rollback_lazy_segment_tree.cpp)・[アルゴリズム解説](algorithms/rollback_lazy_segment_tree.md)
