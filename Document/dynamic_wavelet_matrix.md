# DynamicWaveletMatrix

列の途中に値を挿入したり、値を削除・置換したりしながら、区間内で小さい方から `k` 番目の値や、指定した値の出現回数を調べます。

列 `a` を `std::vector` に格納している場合は、要素型を省略して `sirkit::DynamicWaveletMatrix wm(a);` と書けます。

## 使い方

```cpp
std::vector<std::uint32_t> a{8, 2, 5};
sirkit::DynamicWaveletMatrix<std::uint32_t> wm(a);
wm.insert(1, 3); // [8, 3, 2, 5]
assert(wm.kth_smallest(0, 3, 1) == 3);
assert(wm.count_less(0, 4, 5) == 2);
wm.set(0, 3); // [3, 3, 2, 5]
assert(wm.count(0, 4, 3) == 2);
[[maybe_unused]] const auto removed = wm.erase(2);
assert(removed == 2);
assert(wm.access(2) == 5);
```

[使用例](../Examples/dynamic_wavelet_matrix_example.cpp)

## 値と区間の指定

初期列は `std::span<const T>` で受け取り、構築後に元の列を参照しません。初期列を省略したときは空の列です。

`DynamicWaveletMatrix` をコピーしても、片方の更新はもう片方に影響しません。別のオブジェクトへ移動すると、移動元は空になります。

要素型 `T` には `bool` を除く符号なし整数型を指定します。`Bits` は1以上、`T` の値を表すビット数以下で、既定値はその上限です。例えば値がすべて $2^{20}$ 未満なら、`DynamicWaveletMatrix<std::uint32_t, 20>` と指定できます。上位の不要な段を省けるため、更新や照会の時間と使用メモリを減らせます。

- 構築・挿入・置換で渡す値は下位 `Bits` ビットに収めてください。`count` と `count_less` の検索値には `T` の全域を使えます。
- `size()` は要素数を返し、`empty()` は列が空かどうかを返します。
- 区間は半開区間 `[l,r)` で、位置と順位は0始まりです。`kth_smallest(l,r,k)` には `k < r-l` を満たす順位を指定します。
- `insert(i,x)` は位置 `i` の直前に `x` を挿入します。末尾に追加するには `i == size()` を指定します。
- `erase(i)` は位置 `i` の要素を削除し、その値を返します。
- `access(i)` は位置 `i` の値を返し、`set(i,x)` はその値を `x` に置き換えます。
- `count(l,r,x)` は `x` と等しい要素の個数を、`count_less(l,r,x)` は `x` 未満の要素の個数を返します。

位置・区間・順位が範囲外のときや、格納する値が `Bits` ビットに収まらないときは、`std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると、これらの検査を省きます。挿入で長さが `std::size_t` の上限を超える場合の例外は、設定にかかわらず `std::length_error` です。

構築時の第2引数は互換性のために残しています。第2引数にどの値を渡しても、同じ初期列からは同じ木を構築します。

## 計算量

列の長さを `n`、ビット幅を `B` とします。

| 操作 | 時間 |
| --- | --- |
| 構築 | `O(B(n+1))` |
| `insert`, `erase`, `set` | 償却 `O(B log(n+2))` |
| `access`, `kth_smallest`, `count`, `count_less` | `O(B log(n+2))` |
| `size`, `empty` | `O(1)` |

それまでの最大長を `N` とすると、使用領域は `O(B(1+N/64))` ワードです。更新のない列では [WaveletMatrix](wavelet_matrix.md) が照会を `O(B)` で処理します。

専用処理を使えるのは `std::size_t` が64ビットで、GCC または Clang を使って x86-64 向けにビルドした場合です。対応する CPU では AVX2 を利用し、照会では POPCNT も使います。`SIRKIT_DISABLE_SIMD` を定義すると、これらの専用処理を除いてビルドできます。

[アルゴリズム解説](algorithms/dynamic_wavelet_matrix.md)
