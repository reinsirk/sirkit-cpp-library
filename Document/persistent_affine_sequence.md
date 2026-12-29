# 永続アフィン数列

区間に同じ値を足したり、順序を反転したりしながら、過去の状態でも区間和を求められます。更新の戻り値が新しい数列です。更新前の列を後でも使うなら別の変数に、最新の列だけが必要なら元の変数に代入します。[本体](../DataStructure/Persistent_Affine_Sequence.cpp)

## 構築と区間の指定

`sirkit::PersistentAffineSequence<T> seq(values)` は `values` の要素をコピーします。構築後は入力を破棄できます。`std::vector` からは要素型を推論でき、空列は `sirkit::PersistentAffineSequence<T> seq;` で作れます。

添字は0始まりです。区間 `[l,r)` は `l` を含み、`r` を含みません。`0 <= l <= r <= size()` を満たす必要があります。範囲が不正な場合、入力検査が有効なら `std::out_of_range` を送出します。

| 操作 | 戻り値 |
| --- | --- |
| `size()` / `empty()` | 要素数、空列かどうか |
| `sum(l, r)` / `total()` | 区間和、列全体の和。空の範囲の和は0 |
| `affine(l, r, a, b)` | 区間の各要素 `x` を `a*x+b` に変えた列。加算なら `a=1`、代入なら `a=0` |
| `reverse(l, r)` | 区間内の順序を反転した列 |
| `slice(l, r)` | 区間だけを取り出した長さ `r-l` の列 |
| `split(k)` | `[0,k)` と `[k,size())` に分けた列の組。両端でも分割可能 |
| `copy_from(l, r, other)` | `[l,r)` を `other` の同じ添字の区間で置き換えた列。`r <= other.size()` も必要 |
| `replace(l, r, other)` | `[l,r)` を `other` 全体で置き換えた列。異なる長さでもよい |
| `concat(other)` | 末尾に `other` を連結した列 |

## 使用例

```cpp
const std::array<std::int64_t, 5> values{1, 2, 3, 4, 5};
const sirkit::PersistentAffineSequence<std::int64_t> before(values);
const auto after = before.affine(1, 3, 1, 10);              // 1, 12, 13, 4, 5
const auto copied = after.replace(2, 4, before.slice(0, 2)); // 1, 12, 1, 2, 5
assert(copied.total() == 21);
assert(before.total() == 15);
```

例では更新前の先頭2要素を、更新後の別の位置にコピーしたいので、`slice` と `replace` を組み合わせます。同じ位置を元に戻すなら `after.copy_from(1, 3, before)` で `1, 2, 3, 4, 5` が得られます。コピー元とコピー先が重なる場合も、操作前の値を使います。

## 制約と計算量

要素数の上限は `INT_MAX` です。構築・連結・置換で上限を超えると `std::length_error` を送出します。`T` には、0 や 1、要素数を表す整数（`int`）からの構築、加算、乗算が必要です。更新では値のコピーや代入も使います。

整数型の場合、計算途中の積や和に加え、複数の変換を合成した係数も型の範囲に収めてください。例えば、0 だけの列でも、2 要素以上の列全体を繰り返し 2 倍すると、値は 0 のまま、保留中の倍率は 2、4、8 と増えていきます。

小さな整数型を使うときは、演算前に値が `int` に変換される場合があります。例えば `int` が 32 ビットの環境では、`std::uint16_t` 同士で 65535 と 65535 を掛けると、結果を代入する前に `int` の上限を超えます。

長さ $n$ の列の構築は $O(n)$ 時間・領域です。サイズ、空判定、全体和、列のコピーは $O(1)$ 時間です。区間和は $O(\log(n+1))$ 時間で、新たな節点を作りません。更新と切り出し、分割、連結は $O(\log(n+m+1))$ 時間で、新たに作る節点も同じオーダーです。$m$ はもう一方の列の長さで、列が一つなら 0 です。

列をコピーすると、二つの列は節点を共有します。列を移動すると、移動元は空になります。どの列からも参照されなくなった節点は解放されます。代入や破棄で節点を解放する際は、その個数に比例する時間が別途かかります。

[実行できる使用例](../Examples/persistent_affine_sequence_example.cpp)・[過去の版からの更新](../Verify/current/submissions/persistent_affine_sequence.cpp)・[区間反転](../Verify/current/submissions/persistent_affine_sequence_reverse.cpp)・[区間コピー](../Verify/current/submissions/persistent_affine_sequence_range_copy.cpp)

[アルゴリズム解説](algorithms/persistent_affine_sequence.md)
