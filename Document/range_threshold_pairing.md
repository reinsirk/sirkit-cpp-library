# 区間内で作れる最大の組数

列の一部分から、条件を満たす組をできるだけ多く作ります。同じ添字を 2 回使うことはできません。例えば軽い順に並べた品物を「重さが 2 倍以上」「重さの差が 10 以上」といった条件で組み合わせるときに使えます。

## `RangeThresholdPairing`

```text
explicit RangeThresholdPairing(std::span<const int> first_partner);

template <class Range, class Predicate>
    requires std::ranges::random_access_range<const Range> &&
             std::ranges::sized_range<const Range>
RangeThresholdPairing(const Range &values, Predicate can_pair);
```

列の長さを $n$ とします。添字は 0 始まりです。位置 $i$ の右側で組める相手の集合を $[b_i,n)$ と表せるときに使います。最初の相手の添字 $b_i$ は非減少で、$i<b_i\le n$ を満たす必要があります。相手がいないときは $b_i=n$ です。

- `first_partner` には $b_i$ を順に渡します。範囲外の値や前の値より小さい値があると `std::invalid_argument` を送出します。
- `values` には長さを取得できてランダムアクセスできる列を渡します。$i<j$ のときに `can_pair(values[i], values[j])` が真なら組めるとみなします。上の条件を満たすことは呼び出し側で保証してください。

どちらの方法でも入力の参照や判定関数を保持しません。$n$ が `INT_MAX` を超えると、検査の設定にかかわらず `std::length_error` を送出します。判定を定数時間とすると、構築の時間と領域は $O(n+1)$ です。

## `size`

```text
int size() const noexcept;
```

列の長さを $O(1)$ 時間で返します。

## `max_pairs`

```text
int max_pairs(int l, int r) const;
```

半開区間 $[l,r)$ から作れる最大の組数 $k$ を $O(1)$ 時間で返します。空区間や 1 要素の区間では 0 を返します。各照会は独立です。

$0\le l\le r\le n$ を満たさないと `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると、区間と `first_partner` の検査を省きます。

## `pairs`

```text
std::vector<std::pair<int, int>> pairs(int l, int r) const;
```

`max_pairs(l,r)` と同じ条件で、最大の組数を実現する添字の組を返します。$0\le s<k$ に対して、戻り値の $s$ 番目は $(l+s,r-k+s)$ です。組を作れない場合は空の列を返します。時間と戻り値の領域は $O(k+1)$ です。

## 使用例

```cpp
const std::array a{1, 2, 3, 4, 7, 8};
const auto doubled = [](int x, int y) { return 2 * x <= y; };
const sirkit::RangeThresholdPairing pairing(a, doubled);
assert(pairing.size() == 6);
assert(pairing.max_pairs(0, 6) == 3);

const std::vector<std::pair<int, int>> expected{{1, 3}, {2, 4}};
assert(pairing.pairs(1, 5) == expected);

const std::array first{1, 3, 4, 5, 6, 6};
const sirkit::RangeThresholdPairing by_index(first);
assert(by_index.pairs(1, 5) == expected);
```

区間 $[1,5)$ の値は `{2, 3, 4, 7}` です。値の組としては $(2,4)$ と $(3,7)$ を選んでいます。

[本体](../Algorithm/Range_Threshold_Pairing.cpp)・[使用例](../Examples/range_threshold_pairing_example.cpp)・[AtCoder Verify](../Verify/current/submissions/range_threshold_pairing.cpp)

[アルゴリズム解説](algorithms/range_threshold_pairing.md)
