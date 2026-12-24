# ペアのXORの順位

整数列から異なる2か所を選び、2つの値の排他的論理和（XOR）を求めます。すべての組を列挙せずに、指定順位のXORや、しきい値を下回る組の個数を調べられます。

## PairXorOrder(values)

```cpp
explicit PairXorOrder(std::vector<T> values);
```

`T` は `bool` を除く64ビット以下の符号なし整数です。配列は `UINT32_MAX` 要素までで、空でも構いません。入力をコピーして整列します。以後入力が不要なら `std::move(values)` で渡せます。

```cpp
const std::vector<std::uint32_t> a{1, 1, 2, 4};
const sirkit::PairXorOrder order(a);
// 6組のXORは昇順に 0, 3, 3, 5, 5, 6
```

## pair_count()

`std::uint64_t pair_count() const noexcept` は添字が i < j となる組の総数を定数時間で返します。上の例では、同じ値1を持つ2か所を選ぶ組も数えます。

## kth(k)

`T kth(std::uint64_t k) const` はXORを昇順に並べたときの **0始まり** の k 番目を返します。`k < pair_count()` が必要です。検査有効時に範囲外の順位を渡すと `std::out_of_range` が発生します。

```cpp
assert(order.kth(0) == 0);
assert(order.kth(2) == 3);
assert(order.kth(order.pair_count() - 1) == 6);
```

## count_less(bound)

`std::uint64_t count_less(T bound) const` はXORが `bound` **未満**の組数を返します。`bound` と同じ値は含めません。空列や1要素では常に0です。

```cpp
assert(order.count_less(3) == 1);
assert(order.count_less(4) == 3);
```

## 計算量

要素数を n、最小値と最大値のXORのビット幅を B とします。整数幅を固定すると構築は O(n+1) 時間・領域です。`kth(0)` は O(n) 時間、追加領域 O(1) です。一般の順位と個数の照会は O(n(1+B)+1) 時間、追加領域 O(n+1) です。

[使用例](../Examples/pair_xor_order_example.cpp)・[Verify](../Verify/current/submissions/pair_xor_order.cpp)・[アルゴリズム解説](algorithms/pair_xor_order.md)
