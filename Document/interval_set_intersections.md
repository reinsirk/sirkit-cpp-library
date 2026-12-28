# 区間集合どうしの共通部分の長さ

たとえば機械ごとの稼働記録から、指定した 2 台が同時に動いた時間を求めます。各組の記録は未整列でも構いません。同じ組で重複する時間を一度だけ数えます。[本体](../Algorithm/Interval_Set_Intersections.cpp)

## `IntervalSetIntersections`

```text
struct Interval { std::size_t group; std::int64_t left, right; };
explicit IntervalSetIntersections(std::size_t n = 0, std::span<const Interval> intervals = {});
```

組を $0$ から $n-1$ までの番号で指定します。`Interval` はこのクラス内の型です。組 `group` に半開区間 $[\mathrm{left},\mathrm{right})$ を加えます。端点の値は負でも構いません。空区間は無視します。同じ組で端点が接する区間もまとめます。

入力の区間数を $m$ とすると、構築は $O(1+n+m\log(m+1))$ 時間、$O(1+n+m)$ 領域です。どの組の区間も入力中で左端の昇順に並んでいれば $O(1+n+m)$ 時間です。構築後に元の配列を保持する必要はありません。コピーは独立し、移動構築した後の移動元は空になります。

通常版は組番号が範囲外なら `std::out_of_range`、左端が右端より大きければ `std::invalid_argument` を送出します。以下の操作でも同じです。`SKIP_RUNTIME_CHECKS` でこれらの検査を省く場合は、条件を満たす入力を渡してください。

## `size` と `empty`

```text
std::size_t size() const noexcept;
bool empty() const noexcept;
```

`size()` は組数 $n$、`empty()` は $n=0$ かを返します。区間を持たない組も 1 組です。どちらも $O(1)$ 時間です。

## `length`

```text
std::uint64_t length(std::size_t g) const;
std::uint64_t length(std::size_t g, std::int64_t l, std::int64_t r) const;
```

`length(g)` は組 $g$ の区間の和集合の長さを $O(1)$ 時間で返します。`length(g,l,r)` はそのうち $[l,r)$ に入る長さを返します。まとめた後の区間数を $s$ とすると $O(\log(s+2))$ 時間です。各操作の追加領域は $O(1)$ です。

## `intersection`

```text
std::uint64_t intersection(std::size_t a, std::size_t b) const;
```

指定した 2 組の共通部分の長さを返します。同じ組を指定すると `length(a)` と一致します。まとめた後の区間数を $s,t$ とすると $O(1+s+t)$ 時間、$O(1)$ 追加領域です。どの長さも符号なし 64 ビットで返すため、端点に符号付き 64 ビットの最小値と最大値を使えます。

## `intersections`

```text
using Query = std::pair<std::size_t, std::size_t>;
std::vector<std::uint64_t> intersections(std::span<const Query> queries) const;
```

組番号の対を $q$ 件渡し、`intersection(a,b)` の結果を入力順に取得します。同じ対を何度指定しても構いません。照会が空なら空列です。圧縮後の全組の区間数を $M$ とすると、時間は $O(1+n+q+M\sqrt q)$、返り値を含む追加領域は $O(1+n+M+q)$ です。一括処理の作業領域は呼び出しのたびに確保します。

## 使用例

```cpp
using Index = sirkit::IntervalSetIntersections;
const std::vector<Index::Interval> runs{{0, 4, 7}, {1, 3, 9}, {0, 1, 5}, {0, 8, 10}};
const Index index(3, runs);
const std::vector<Index::Query> pairs{{0, 1}, {2, 0}, {0, 0}};
auto lengths = index.intersections(pairs); // {5, 0, 8}
```

[区間を指定して調べる例](../Examples/interval_set_intersections_example.cpp)・[入退室の記録を扱う AtCoder Verify](../Verify/current/submissions/interval_set_intersections.cpp)

[アルゴリズム解説](algorithms/interval_set_intersections.md)
