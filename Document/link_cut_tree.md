# Link Cut Tree

`LinkCutTree<T,Op>`は、辺を追加・削除する森で頂点の値とパスの和などを管理します。頂点番号は0始まりです。孤立頂点から `link` で辺を足す方法と、親の一覧から森を一括構築する方法があります。 [基本例](../Examples/link_cut_tree_example.cpp)・[非可換合成](../Examples/link_cut_tree_composite_example.cpp)・[遅延作用](../Examples/link_cut_tree_lazy_example.cpp)

以下、Nは頂点数です。値の演算・コピーをO(1)として計算量を記します。

```cpp
sirkit::LinkCutTree<std::int64_t> tree(std::vector<std::int64_t>{2,4,1,7});
tree.link(0,1); tree.link(1,2); tree.link(1,3);
auto sum = tree.path_prod(2,3); // optionalに12が入る。1+4+7。
tree.cut(1,3);
auto missing = tree.path_prod(2,3); // nullopt。
```

同じ頂点へのパスでは集約値がその頂点の値、頂点数が1、辺数が0です。パス操作・`link`・`cut` は根の向きを変える場合があります。根が重要なら `make_root` または `lca` の引数で明示してください。取得も補助木を変更するため非 `const` です。

## 演算とパス更新

左から順に値をまとめるため、結合則を満たす演算 `op` と、その左右の単位元 `identity` を指定します。`op` の戻り値は `T` に暗黙変換できるものとします。パスをたどる順序を保つので、写像の合成のように順序で結果が変わる演算も使えます。

パス全体を更新するときは `LinkCutTree<T, Op, Action, Mapping, Composition>` を使います。

- `mapping(f, value, count)` は、`count` 個の頂点に作用 `f` を施した後の集約値を返します。`value` は更新前の集約値です。
- `composition(newer, older)` は、`older` の後に `newer` を適用する作用を返します。

それぞれの戻り値は `T`、`Action` に暗黙変換できるものとします。区間全体を更新してから集約しても、区間を分けて更新した結果を集約しても同じ値になる必要があります。また、パスを反転する操作と更新の順番を入れ替えても同じ結果になるようにしてください。更新を使わない場合、作用を保存する領域は不要です。

`T` と `Action` には `std::copyable` を満たす型を使います。演算を表すオブジェクトはムーブ構築でき、`const` のまま呼び出せるものとします。デストラクタは例外を投げないようにしてください。途中の計算も含めて値が型の範囲に収まるようにし、コールバックから同じ木を操作しないでください。

値や作用のコピーと各演算が $O(1)$ 時間なら、構築は $O(N+1)$ 時間・領域です。森の操作は1回あたり償却 $O(\log(N+1))$ 時間、最悪 $O(N+1)$ 時間です。

### 可換な集約

和や最小値など、`op(a,b) == op(b,a)` が常に成り立つときは、第6テンプレート引数 `Commutative` に `true` を指定できます。逆順の集約を保存せず、再計算も省きます。既定値は `false` です。整数型 `T` の `std::plus<T>` では指定を省いても同じ最適化を行います。

次の例では頂点の値を合計し、経路上の各頂点に同じ数を足します。頂点数が `n` なら合計は `n * delta` 増えます。

```cpp
using I = std::int64_t;
struct AddToSum {
    I operator()(I delta, I sum, std::size_t n) const {
        return sum + delta * static_cast<I>(n);
    }
};
using Tree = sirkit::LinkCutTree<I, std::plus<>, I, AddToSum, std::plus<>, true>;
const std::vector<I> values{1, 2, 3, 4};
const std::vector<int> parents{-1, 0, 1, 1};
auto tree = Tree::from_parents(values, parents);
tree.apply(2, 3, 10);             // 頂点 2, 1, 3 がそれぞれ 13, 12, 14 に変わる
auto sum = tree.path_prod(3, 2);  // 14 + 12 + 13 = 39
```

可換性が必要なのは頂点の値をまとめる `Op` です。更新の合成 `Composition` は順序によって結果が変わっても構いません。たとえば経路の和を求めるなら、各頂点の値を $ax+b$ に置き換える更新にも `true` を使えます。

### 順序が重要な集約

頂点ごとの写像をパス順に合成するときは、`Commutative` を既定値のまま使います。たとえば $f(x)=2x$ の後に $g(x)=x+1$ を適用すると $2x+1$ ですが、逆順では $2x+2$ になります。

通常は `Op::operator()` だけで両方向を計算できます。計算の一部を共有できる場合は、`Op` に次のような `const` メンバー関数を追加できます。

```cpp
std::pair<T, T> path_aggregate(const T& left, const T& left_rev, const T& value,
                               const T& right, const T& right_rev) const {
    return {(*this)((*this)(left, value), right),
            (*this)((*this)(right_rev, value), left_rev)};
}
```

`left` と `right` はそれぞれ左右の部分木の正順の集約、`left_rev` と `right_rev` は逆順の集約です。空の部分木には両方向とも単位元を使います。ペアの第1要素は正順、第2要素は逆順です。上の式と結果が一致するように計算をまとめてください。たとえば一次関数の合成では、一次係数の積を両方向で共有できます。

## コンストラクタ

```text
explicit LinkCutTree(std::span<const T> values = {}, const T& identity = T{}, Op op = Op{}, Mapping mapping = Mapping{}, Composition composition = Composition{});
explicit LinkCutTree(const std::vector<T>& values, const T& identity = T{}, Op op = Op{}, Mapping mapping = Mapping{}, Composition composition = Composition{});
LinkCutTree(const LinkCutTree& other);
LinkCutTree(LinkCutTree&& other) noexcept;
```

入力値を各頂点に割り当て、辺のない森を構築します。span形で引数を省略すると空の森を作ります。

**制約:** 冒頭の値型・演算の前提を満たすこと。指定する列長は内部容量の上限内です。

**計算量:** N要素にO(N+1)時間・領域。 ムーブ構築はO(1)、コピーは保持領域に比例。

## from_parents

```text
static LinkCutTree from_parents(std::span<const T> values, std::span<const int> parents,
                                const T& identity = T{}, Op op = Op{},
                                Mapping mapping = Mapping{}, Composition composition = Composition{});
```

`parents[v]` に頂点 `v` の親を指定します。根には `-1` を渡します。値の列と親の列は同じ長さです。親の範囲を外れた場合は `std::out_of_range`、列長の不一致や閉路がある場合は `std::invalid_argument` を送出します。初期化は $O(N+1)$ 時間・領域です。

## link

```text
bool link(int first, int last);
```

異なる木の2頂点を辺で結びtrueを返します。既に連結ならfalseです。

**制約:** 指定する頂点は0<=v<size()。演算中の例外後はusable()を確認すること。

**計算量:** 1回の操作は償却O(log(N+1))。演算・値のコピーをO(1)とします。

## cut

```text
bool cut(int first, int last);
```

2頂点間の直接の辺を削除してtrueを返します。辺がなければfalseです。

**制約:** 指定する頂点は0<=v<size()。演算中の例外後はusable()を確認すること。

**計算量:** 1回の操作は償却O(log(N+1))。演算・値のコピーをO(1)とします。

## connected

```text
bool connected(int first, int last);
```

2頂点が同じ木にあればtrueを返します。

**制約:** 指定する頂点は0<=v<size()。演算中の例外後はusable()を確認すること。

**計算量:** 1回の操作は償却O(log(N+1))。演算・値のコピーをO(1)とします。

## get

```text
T get(int vertex);
```

頂点の現在値を返します。

**制約:** 指定する頂点は0<=v<size()。演算中の例外後はusable()を確認すること。

**計算量:** 1回の操作は償却O(log(N+1))。演算・値のコピーをO(1)とします。

## set

```text
void set(int vertex, const T& value);
```

頂点の値をvalueへ置き換えます。

**制約:** 指定する頂点は0<=v<size()。演算中の例外後はusable()を確認すること。

**計算量:** 1回の操作は償却O(log(N+1))。演算・値のコピーをO(1)とします。

## transform

```text
template<class Fn> void transform(int vertex, Fn&& function);
```

頂点の現在値へ関数を適用して置き換えます。

**制約:** 指定する頂点は0<=v<size()。演算中の例外後はusable()を確認すること。

**計算量:** 1回の操作は償却O(log(N+1))。演算・値のコピーをO(1)とします。

## path_prod

```text
std::optional<T> path_prod(int first, int last);
```

first→lastの頂点値を順に集約したoptional<T>を返します。非連結ならnulloptです。

**制約:** 指定する頂点は0<=v<size()。演算中の例外後はusable()を確認すること。

**計算量:** 1回の操作は償却O(log(N+1))。演算・値のコピーをO(1)とします。

## path_size

```text
std::size_t path_size(int first, int last);
```

経路の頂点数を返します。非連結なら0です。

**制約:** 指定する頂点は0<=v<size()。演算中の例外後はusable()を確認すること。

**計算量:** 1回の操作は償却O(log(N+1))。演算・値のコピーをO(1)とします。

## path_length

```text
std::optional<std::size_t> path_length(int first, int last);
```

経路の辺数をoptionalで返します。非連結ならnulloptです。

**制約:** 指定する頂点は0<=v<size()。演算中の例外後はusable()を確認すること。

**計算量:** 1回の操作は償却O(log(N+1))。演算・値のコピーをO(1)とします。

## kth_on_path

```text
std::optional<int> kth_on_path(int first, int last, std::size_t k);
```

first→lastの0始まりk番目の頂点をoptionalで返します。非連結・範囲外ならnulloptです。

**制約:** 指定する頂点は0<=v<size()。演算中の例外後はusable()を確認すること。

**計算量:** 1回の操作は償却O(log(N+1))。演算・値のコピーをO(1)とします。

## make_root

```text
void make_root(int vertex);
```

指定頂点を所属する木の根にします。

**制約:** 指定する頂点は0<=v<size()。演算中の例外後はusable()を確認すること。

**計算量:** 1回の操作は償却O(log(N+1))。演算・値のコピーをO(1)とします。

## find_root

```text
int find_root(int vertex);
```

所属する木の現在の根を返します。

**制約:** 指定する頂点は0<=v<size()。演算中の例外後はusable()を確認すること。

**計算量:** 1回の操作は償却O(log(N+1))。演算・値のコピーをO(1)とします。

## lca

```text
std::optional<int> lca(int root, int first, int last);
```

rootを根としたときの2頂点のLCAをoptionalで返します。3頂点すべてが同じ木に属していなければnulloptです。

**制約:** 指定する頂点は0<=v<size()。演算中の例外後はusable()を確認すること。

**計算量:** 1回の操作は償却O(log(N+1))。演算・値のコピーをO(1)とします。

## apply

```text
void apply(int vertex, const Action& action) requires(has_action);
bool apply(int first, int last, const Action& action) requires(has_action);
```

頂点または経路へ作用を適用します。経路版は非連結ならfalse、適用時trueです。

**制約:** 作用を設定した型だけで使用可。有効な頂点番号を渡すこと。

**計算量:** 1回の操作は償却O(log(N+1))。演算・値のコピーをO(1)とします。

## size

```text
std::size_t size() const noexcept;
```

要素数を返します。

**制約:** 共通の型・演算条件を満たすこと。reset・clearは無効状態からの復旧にも使えます。

**計算量:** O(1)。

## empty

```text
bool empty() const noexcept;
```

空ならtrueを返します。

**制約:** 共通の型・演算条件を満たすこと。reset・clearは無効状態からの復旧にも使えます。

**計算量:** O(1)。

## usable

```text
bool usable() const noexcept;
```

演算中の例外によって無効化されていなければtrueを返します。

**制約:** 共通の型・演算条件を満たすこと。reset・clearは無効状態からの復旧にも使えます。

**計算量:** O(1)。

## reset

```text
void reset(std::span<const T> values);
void reset(const std::vector<T>& values);
```

現在の演算設定で値を取り込み、全頂点が孤立した森を作り直します。

**制約:** 共通の型・演算条件を満たすこと。reset・clearは無効状態からの復旧にも使えます。

**計算量:** O(旧N+新N+1)時間・新列の保持領域。

## clear

```text
void clear() noexcept;
```

空の森にして無効状態も復旧します。

**制約:** 共通の型・演算条件を満たすこと。reset・clearは無効状態からの復旧にも使えます。

**計算量:** O(旧N+1)の上界。要素・設定の破棄費用を含みます。

## swap

```text
void swap(LinkCutTree& other) noexcept;
friend void swap(LinkCutTree& first, LinkCutTree& second) noexcept;
```

内容と設定を交換します。

**制約:** 共通の型・演算条件を満たすこと。reset・clearは無効状態からの復旧にも使えます。

**計算量:** O(1)。値型・比較器のswapの費用は別です。

## 所有権と検査

コピーは頂点・辺・遅延の領域が独立し、演算設定はconstで共有します。移動はnoexcept・O(1)、移動元は同じ設定の空の森として再利用できます。コピー代入・resetは確保やコピーの失敗時に元を保ちます。resetはO(旧N+新N+1)、clearはO(N+1)です。

森操作中に値のコピーや演算で例外が出ると `usable() == false` になり、以後の森操作は `std::logic_error` を投げます。`reset`・`clear`・代入のいずれかで復旧してください。無効な木をコピー・移動した先も復旧が必要です。演算の外部状態は巻き戻しません。

頂点番号は既定で検査し、`SKIP_RUNTIME_CHECKS`で除きます。N<=INT_MAXの容量保護、接続・辺・順位による戻り値、例外後の無効化は常に維持します。番号の入力検査エラーでは無効化しません。

数学的参考は[Nyaan](https://nyaannyaan.github.io/library/lct/link-cut-base.hpp)と[Luzhiled](https://ei1333.github.io/library/structure/dynamic-tree/lazy-link-cut-tree.hpp)です。実装は独立に組み立て、内部配置と検証結果は作業記録に置きます。

## operator=

```text
LinkCutTree& operator=(const LinkCutTree& other);
LinkCutTree& operator=(LinkCutTree&& other) noexcept;
```

コピーまたはムーブで内容を置き換え、自身への参照を返します。コピーは独立した内容を持ちます。

**制約:** 型・所有・例外保証は共通の説明に従います。

**計算量:** 保持する配列・ノードのコピーと旧内容の破棄に比例。ムーブ構築とは異なり、代入では旧内容の解放費用も含みます。

[アルゴリズム解説](algorithms/link_cut_tree.md)
