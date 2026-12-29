# 等差にずらした集合の mex の総和

[ModularShiftMex](../Math/Modular_Shift_Mex.cpp) は、集合をずらす量が等差数列で決まるときに、各時刻の mex を合計します。要素を追加・削除した直後にも総和を定数時間で取得できます。mex は集合に含まれない最小の非負整数です。

```cpp
sirkit::ModularShiftMex values(2, 3, 1);
values.insert(0);
values.insert(2);
assert(values.mex_at(0) == 1); // {0, 2}
assert(values.mex_at(1) == 2); // {1, 0}
assert(values.sum() == 3);
assert(values.mex_at(2) == 0); // {2, 1} は総和の対象外
```

法を $m$、$0$ から $m-1$ までを直線上に並べたときの占有区間数を $r$ とします。上の例では $0$ と $2$ が離れているので $r=2$ です。必要な領域は $O(r+1)$ です。互除法の各段で使う値も保存しますが、法は32ビットの整数なので、段数は最大64です。以下では、この表の領域とコピーにかかる時間を定数とみなします。

区間数が多い場合には、検索用の索引を最大1つ追加します。索引の大きさは、辞書の反復子が8バイトの環境で約66 KiBです。

## `ModularShiftMex` の構築

```text
ModularShiftMex(std::uint32_t count, std::uint32_t modulus,
                std::int64_t step, std::int64_t start = 0);
```

空集合を作ります。時刻 $k$ では各要素 $x$ を $(x+\mathrm{start}+\mathrm{step}\cdot k)\bmod m$ に移して mex を求めます。`sum()` の対象は $0\le k<\mathrm{count}$ です。

`step` と `start` には負の値も使えます。`modulus` が0なら `std::invalid_argument` を投げます。構築は $O(1)$ 時間です。

## 更新

`insert`、`erase`、`contains` には $0\le\mathrm{value}<m$ が必要です。範囲外なら `std::out_of_range` を投げ、集合は変わりません。`SKIP_RUNTIME_CHECKS` を定義しても、これらの値と構築時の法は検査します。

追加・削除の途中でメモリの確保に失敗しても、集合と総和は変更前のままです。

### `insert`

```text
bool insert(std::uint32_t value);
```

`value` を追加すると `true` を返します。すでにある値は追加せず、`false` を返します。初回は $O(\log(m+1))$ 時間、以降は $O(\log(r+2))$ 時間です。

### `erase`

```text
bool erase(std::uint32_t value);
```

`value` を削除すると `true` を返します。値がなければ `false` を返します。時間は $O(\log(r+2)+\log(m+1))$ です。集合が全体を占めていないときは、占有区間の端の値を $O(\log(r+2))$ 時間で削除できます。

### `clear`

```text
void clear() noexcept;
```

構築時の設定を保ったまま、集合を空にします。時間は $O(r+1)$ です。

## 総和と集合の状態

### `sum`

```text
std::uint64_t sum() const noexcept;
```

`count` 回分の mex の総和を $O(1)$ 時間で返します。上限は $m\cdot\mathrm{count}<2^{64}$ で、`count` が0なら総和も0です。

### `mex_at`

```text
std::uint32_t mex_at(std::uint32_t k) const noexcept;
```

時刻 `k` の mex を $O(\log(r+2))$ 時間で返します。`k` は `count` 以上でも指定できます。集合が空なら0、すべての値がそろっていれば $m$ です。

### `contains`

```text
bool contains(std::uint32_t value) const;
```

ずらす前の集合に `value` があれば `true` を返します。値の範囲は `insert` と同じです。時間は $O(\log(r+2))$ です。

### `size`

```text
std::uint32_t size() const noexcept;
```

集合の要素数を $O(1)$ 時間で返します。同じ値を複数回追加しても1個と数えます。

### `empty`

```text
bool empty() const noexcept;
```

集合が空なら `true` を返します。時間は $O(1)$ です。

## コピーと移動

### コピー構築・移動構築

```text
ModularShiftMex(const ModularShiftMex &);
ModularShiftMex(ModularShiftMex &&other) noexcept(std::is_nothrow_default_constructible_v<Blocks>);
```

コピーは $O(r+1)$ 時間で、コピー後はそれぞれ独立に更新できます。移動は $O(1)$ 時間で、移動元は同じ設定の空集合になります。`Blocks` は実装内で区間を管理する辞書の型です。

### `operator=`

```text
ModularShiftMex &operator=(ModularShiftMex other) noexcept;
```

引数をコピーまたは移動して代入し、自分自身への参照を返します。自己代入では内容を保ちます。引数のコピーに失敗したときも、代入先は変わりません。代入前の区間数を $s$ とすると、引数の構築時間に加えて元の集合の破棄に $O(s+1)$ 時間かかります。

同じファイルにある `sum_floor_linear` と `min_of_mod_of_linear` の使い方は[床関数の和](floor_sum.md)にまとめています。

[使用例](../Examples/modular_shift_mex_example.cpp) ／ [Verify](../Verify/current/submissions/modular_shift_mex_abc465_g.cpp)

[アルゴリズム解説](algorithms/modular_shift_mex.md)
