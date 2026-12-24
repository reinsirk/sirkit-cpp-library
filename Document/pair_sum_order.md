# ペアの和の順位

すべてのペアを並べずに、指定順位の和、上位・下位の合計、和が指定値以下になる組の個数を求めます。

## `PairSumOrder`

```cpp
explicit PairSumOrder(std::span<const std::int64_t> values);
PairSumOrder(std::span<const std::int64_t> left, std::span<const std::int64_t> right);
```

1列では `i < j` の組、2列では両方から1要素ずつ選んだ全組が対象です。同じ値でも添字が違えば別の組として数えます。同じ配列を2回渡すと、自分自身との組も含み、左右を入れ替えた組を区別します。各列長は `UINT32_MAX` 以下とし、合計要素数を $N$ とすると $O(N+1)$ 時間・$O(N+1)$ 領域で列を複製して整列します。

例えば2列 `{1, 4}` と `{2, 2, 6}` では、和を小さい順に並べると 3, 3, 6, 6, 7, 10 です。全組を列挙する必要はありません。

```cpp
const std::vector<std::int64_t> a{1, 4}, b{2, 2, 6};
const sirkit::PairSumOrder pairs(a, b);
assert(pairs.count_below(6) == 2);
assert(pairs.count_equal(6) == 2);
assert(pairs.kth_smallest(3) == 6); // 順位は1始まり
assert(pairs.kth_largest(2) == 7);
assert(pairs.kth_smallest_fast(4) == 6);
assert(pairs.sum_smallest(3) == 12);
assert(pairs.sum_largest(3) == 23);
```

2列の長さを短い順に $s,t$ とします。$s>0$ のとき個数の照会は $O(s\log(1+t/s))$ 時間です。例えば片方が1要素なら、もう片方の長さに対して対数時間で済みます。片方が空なら個数は常に0です。照会の追加領域は $O(1)$ です。

## `size`

```cpp
std::uint64_t size() const noexcept;
```

全組数を $O(1)$ 時間で返します。

## `empty`

```cpp
bool empty() const noexcept;
```

選べる組がないときに `true` を返します。1列なら要素数が2未満のとき、2列ならどちらかが空のときです。$O(1)$ 時間です。

## `sorted_left`

```cpp
std::span<const std::int64_t> sorted_left() const noexcept;
```

昇順に整列した左の列を $O(1)$ 時間で参照します。参照は元のオブジェクトが存続し、代入やムーブで置き換えられるまで有効です。

## `sorted_right`

```cpp
std::span<const std::int64_t> sorted_right() const noexcept;
```

右の列を同じ条件で参照します。1列で構築した場合は `sorted_left()` と同じ列です。

## `count_below`

```cpp
std::uint64_t count_below(std::int64_t x) const noexcept;
```

和が `x` より小さい組の個数を $O(N+1)$ 時間で返します。和が `std::int64_t` の範囲を超える場合も整数として比較します。

## `count_at_most`

```cpp
std::uint64_t count_at_most(std::int64_t x) const noexcept;
```

和が `x` 以下の組の個数を $O(N+1)$ 時間で返します。

## `count_equal`

```cpp
std::uint64_t count_equal(std::int64_t x) const noexcept;
```

和が `x` と等しい組の個数を $O(N+1)$ 時間で返します。

## `kth_smallest`

```cpp
std::optional<std::int64_t> kth_smallest(std::uint64_t rank) const;
```

小さい方から1始まりで `rank` 番目の和を求めます。順位が範囲外なら `std::nullopt`、その和を `std::int64_t` で表せなければ `std::overflow_error` です。$O(64(N+1))$ 時間・$O(1)$ 追加領域で求まります。

## `kth_largest`

```cpp
std::optional<std::int64_t> kth_largest(std::uint64_t rank) const;
```

大きい方から数える場合はこちらを使います。順位、範囲外の動作、計算量は `kth_smallest` と同じです。

## `kth_smallest_fast`

```cpp
std::optional<std::int64_t> kth_smallest_fast(std::uint64_t rank) const;
```

小さい方から `rank` 番目の和を返します。順位は1始まりです。例えば和が 3, 3, 6, 6, 7, 10 のとき、`rank = 4` の答えは 6 です。範囲外の順位には `std::nullopt` を返し、その順位の和が符号付き64ビットに収まらなければ `std::overflow_error` を投げます。

値域が広く2列の長さが近い場合は、和を行と列の両方で昇順に並べた行列を必要な分だけ参照します。値域が狭い場合や重複が多い場合は、出現回数の表や個数の二分探索も使います。固定幅整数で最悪 $O(N+1)$ 時間・追加領域です。一時領域を定数に抑えるには `kth_smallest` を使います。

## `kth_largest_fast`

```cpp
std::optional<std::int64_t> kth_largest_fast(std::uint64_t rank) const;
```

大きい方から1始まりの `rank` 番目の和を返します。範囲外の扱い、例外、計算量は `kth_smallest_fast` と同じです。

## `sum_smallest`

```cpp
std::optional<std::int64_t> sum_smallest(std::uint64_t k) const;
```

ペアの和を小さい方から `k` 個選んだ合計を返します。和が同じペアが複数あっても、ちょうど `k` 個になるまで数えます。例えば 3, 3, 6, 6, 7, 10 の先頭3個なら $3+3+6=12$ です。

`k = 0` のときは空の列でも 0 です。`k > size()` なら `std::nullopt` を返します。個々の和が符号付き64ビットの範囲を超えても計算を続け、最後の合計が収まらない場合に `std::overflow_error` を投げます。固定幅整数で最悪 $O(N+1)$ 時間・追加領域です。

## `sum_largest`

```cpp
std::optional<std::int64_t> sum_largest(std::uint64_t k) const;
```

大きい方から `k` 個選んだ合計を返します。`k = 0` や範囲外の扱い、例外、計算量は `sum_smallest` と同じです。

例えば同じ2人を選べて左右を区別するなら、同じ配列を2回渡します。次の例では最大の 8 と、別々の組から得られる 5 を2個使います。

```cpp
const std::array<std::int64_t, 2> scores{1, 4};
const sirkit::PairSumOrder ordered(scores, scores);
assert(ordered.size() == 4);
assert(ordered.sum_largest(3) == 18); // (4+4) + (4+1) + (1+4)
```

## 使用例

```cpp
const std::array<std::int64_t, 4> values{3, 1, 2, 2};
const sirkit::PairSumOrder order(values);
assert(order.count_equal(4) == 2);
assert(order.kth_smallest(1) == 3);
assert(order.kth_largest_fast(2) == 5);
assert(order.sum_largest(3) == 14); // 5 + 5 + 4
```

[実装](../Algorithm/Pair_Sum_Order.cpp)・[使用例の全体](../Examples/pair_sum_order_example.cpp)・[個数のVerify](../Verify/current/submissions/pair_sum_order_count.cpp)・[上位和のVerify](../Verify/current/submissions/pair_sum_order_handshake.cpp)

[アルゴリズム解説](algorithms/pair_sum_order.md)
