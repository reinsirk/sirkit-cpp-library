# 作れる部分和と最短の接頭辞

`sirkit::SubsetSumTable` は非負整数列の各要素を高々 1 回使って作れる和をすべて記録します。各和について、先頭から何個の要素があれば足りるかも分かります。このように先頭から順に取り出した列が接頭辞です。

- 総和が小さく、異なる和の個数や複数の目標値を調べるなら、この表を一度構築して使えます。
- 目標値が 1 個で総和よりずっと小さいなら、[subset_sum](subset_sum.md) でその目標値までの状態だけを持つほうが向いています。

```cpp
const std::array<std::size_t, 5> values{0, 3, 5, 3, 6};
const sirkit::SubsetSumTable sums(values);
assert(sums.total() == 17 && sums.count() == 10);
assert(!sums.reachable(4));
assert(sums.first_prefix(6) == 4);
assert((sums.restore(6) == std::vector<std::size_t>{1, 3}));
```

和 6 は先頭の 4 個にある 3 を 2 個選ぶと作れます。最後の 6 を選ぶと 1 個で済みますが、`restore` が優先するのは接頭辞の短さです。

## 構築

```text
explicit SubsetSumTable(std::span<const std::size_t> values)
```

空列や 0、同じ値が複数ある列も扱えます。構築後に入力を変更したり破棄したりしても結果は変わりません。表をコピーすると読み取り専用のデータを共有します。

要素数を $n$、総和を $S$ として、構築は $O(n+S+1)$ 時間、$O(S+1)$ 領域です。正の要素に共通の約数がある場合は最大公約数で割って表を小さくします。

総和が `std::size_t` に収まらないときは `std::overflow_error`、接頭辞の長さを記録する表が `std::vector` の長さの上限を超えるときは `std::length_error` を投げます。どちらの検査も `SKIP_RUNTIME_CHECKS` の指定にかかわらず行います。

## `total`

```text
std::size_t total() const noexcept
```

入力の総和 $S$ を $O(1)$ 時間で返します。

## `count`

```text
std::size_t count() const noexcept
```

作れる和が何種類あるかを $O(1)$ 時間で返します。同じ和を何通りで作れても 1 種類と数えます。何も選ばずに作れる 0 を含むため、空列でも答えは 1 です。

## `reachable`

```text
bool reachable(std::size_t target) const noexcept
```

和 `target` を作れるかどうかを $O(1)$ 時間で返します。`target` が $S$ を超える場合は `false` です。

## `first_prefix`

```text
std::optional<std::size_t> first_prefix(std::size_t target) const noexcept
```

先頭の $k$ 個から和 `target` を作れる最小の $k$ を $O(1)$ 時間で返します。0 の要素も接頭辞の長さに含めます。和 0 では 0、作れない和では `std::nullopt` です。

## `restore`

```text
std::optional<std::vector<std::size_t>> restore(std::size_t target) const
```

`first_prefix(target)` が示す接頭辞から和 `target` を作る添字を 1 組選び、元の列の 0 始まりの添字を昇順で返します。値が等しくても添字が異なれば別々に選べます。値 0 の要素は選びません。

和 0 では値を持つ空列、作れない和では `std::nullopt` です。返す添字が $k$ 個なら時間と返り値の領域は $O(k+1)$、作れないときはどちらも $O(1)$ です。

[使用例](../Examples/subset_sum_table_example.cpp) ／ [異なる和の個数の Verify](../Verify/current/submissions/subset_sum_table_count.cpp) ／ [復元の Verify](../Verify/current/submissions/subset_sum_table_restore.cpp)

[アルゴリズム解説](algorithms/subset_sum_table.md)
