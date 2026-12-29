# 二次元スパーステーブル

`sirkit::SparseTable2D<T, Op>` は更新のない表を前処理し、指定した長方形内の最小値・最大値・最大公約数などを `O(1)` 時間で求めます。

`op` には `const` で呼び出せる二項演算を渡します。結合則と交換則に加え、`op(x, x) == x`（冪等性）が必要です。この等式は演算の性質を表し、要素型に `operator==` は必要ありません。

例えば `std::gcd` には非負の整数を使います。`std::gcd(-6, -6)` は `6` なので、負の値を含めると冪等性を満たしません。以下では演算と要素のコピーにかかる時間を `O(1)` とします。

## SparseTable2D

```text
explicit SparseTable2D(const std::vector<std::vector<T>> &grid, Op op);
SparseTable2D(std::size_t height, std::size_t width, std::span<const T> row_major, Op op);
```

入力は各行の長さが等しい `grid`、または全行を順に連結した `height * width` 要素の `row_major` です。構築時に各要素をコピーするため、構築後に入力を変更しても照会結果は変わりません。

どちらも `std::vector` から要素型を推論できます。ただし、`std::vector<bool>` は `std::span<const bool>` に変換できません。`bool` の表には `std::vector<std::vector<bool>>` を使えます。

`H` 行 `W` 列の表を構築する時間は `O(H+1+HW log(H+1) log(W+1))`、必要な領域は `O(1+HW log(H+1) log(W+1))` です。

行数と列数の積が `std::vector<T>().max_size()` を超えると `std::length_error` を送出します。検査が有効なときは、行の長さがそろわない場合や `row_major` の要素数が合わない場合に `std::invalid_argument` を送出します。

## prod

```text
T prod(std::size_t top, std::size_t left, std::size_t bottom, std::size_t right) const;
```

行番号が `[top, bottom)`、列番号が `[left, right)` の範囲にある要素を `op` でまとめた値を返します。所要時間は `O(1)` です。

行・列はともに 0 始まりで、`top < bottom <= height()` かつ `left < right <= width()` が必要です。検査が有効な場合、条件を満たさないと `std::out_of_range` を送出します。

## 大きさ

```text
std::size_t height() const noexcept;
std::size_t width() const noexcept;
bool empty() const noexcept;
```

`height()` は行数、`width()` は列数を返します。`empty()` は行数か列数が 0 のとき `true` を返します。いずれも `O(1)` 時間です。

## 使用例

```cpp
const std::vector<std::vector<int>> grid{{4, 2, 8}, {6, 5, 1}};
const sirkit::SparseTable2D table(grid, [](int a, int b) { return std::min(a, b); });
assert(table.prod(0, 0, 2, 2) == 2);
assert(table.prod(0, 1, 2, 3) == 1);
```

[完全な使用例](../Examples/sparse_table_2d_example.cpp)

[アルゴリズム解説](algorithms/sparse_table_2d.md)
