# 単調行列の順位選択

各行を左から右へ、各列を上から下へ読んだとき、どちらも昇順になっている表を扱います。全マスを小さい順に並べたときの指定順位の値や、同じ値が占める順位の範囲を求めます。行列をメモリに置かず、必要なマスをその場で計算できます。

## `sorted_matrix_select(h, w, rank, at, less)`

```cpp
template<class At, class Less = std::less<>>
auto sorted_matrix_select(std::size_t h, std::size_t w, std::uint64_t rank,
                          At &&at, Less less = {})
    -> std::optional<std::decay_t<decltype(at(h, w))>>;
```

- `h` は行数、`w` は列数です。長方形でも使えます。
- `rank` は **0始まり** です。同じ値が3マスにあれば3個と数えます。表が空のときや、`rank` がマスの総数以上のときは `std::nullopt` を返します。
- `at(i, j)` で上から `i` 行目、左から `j` 列目の値を返してください。添字はどちらも0始まりです。戻り値はコピーして並べ替えられる値か、その参照にします。呼び出し中は何度参照しても同じ値を返す必要があります。
- `less` は順序を決める比較関数です。省略すると小さい順に選びます。行も列も降順の表には `std::greater<>{}` を渡すと、大きい順に選べます。

例えば、昇順の非負整数列から1個ずつ選んだ積のうち、5番目に小さい値を求めます。

```cpp
const std::vector<int> a{2, 3, 5}, b{1, 2, 3, 4};
auto product = [&](std::size_t i, std::size_t j) {
    return std::int64_t(a[i]) * b[j];
};
auto fifth = sirkit::sorted_matrix_select(a.size(), b.size(), 4, product);
assert(fifth == 6);
```

積が収まる型へ変換してから掛けます。負数が混じると、一方の値を増やしたときに積が減ることがあります。符号が混在する積には [PairProductOrder](pair_product_order.md) が使えます。

## `sorted_matrix_equal_range(h, w, value, at, less)`

```cpp
template<class T, class At, class Less = std::less<>>
std::pair<std::uint64_t, std::uint64_t> sorted_matrix_equal_range(
    std::size_t h, std::size_t w, const T &value, At &&at, Less less = {});
```

`value` と比較上等しいマスが占める0始まりの半開区間 `[first, last)` を返します。昇順なら `first` は `value` 未満の個数、`last` は `value` 以下の個数です。該当するマスがなければ両端が一致します。ほかの引数は `sorted_matrix_select` と同じです。

```cpp
// 上の積の表には 2×3 と 3×2 の2通りで6が現れる。
auto [first, last] = sirkit::sorted_matrix_equal_range(a.size(), b.size(), 6, product);
assert(first == 4 && last == 6);
```

## 制約と計算量

両関数とも各辺の長さは `UINT32_MAX` 以下です。検査が有効なら上限を超えると `std::length_error` を送出します。全マスの整列状態は検査しません。比較関数には狭義弱順序を指定してください。

マスの参照、比較、値のコピーと移動が定数時間の場合、どちらも最悪 $O(h+w+1)$ 時間です。追加領域は順位選択で $O(h+w+1)$、順位区間の計算で $O(1)$ です。入力の整列にかかる時間は別途必要です。

[使用例](../Examples/sorted_matrix_selection_example.cpp)・[ARC037 C の検証コード](../Verify/current/submissions/sorted_matrix_selection.cpp)・[独立参照テスト](../Verify/current/tests/sorted_matrix_selection_reference_test.cpp)

[アルゴリズム解説](algorithms/sorted_matrix_selection.md)
