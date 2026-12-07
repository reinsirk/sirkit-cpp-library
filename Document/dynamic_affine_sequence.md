# 可変長列のアフィン更新と区間和

`sirkit::DynamicAffineSequence<Mod>` は、挿入、削除、区間反転、区間アフィン更新と区間和を扱います。和と各要素は法 `Mod` の最小非負剰余です。既定の法は `998244353` で、$2\le\mathrm{Mod}<2^{30}$ の合成数も使えます。

位置は0始まりで、区間は半開区間 `[l,r)` です。下表の $n$ は操作時の要素数です。

| 操作 | 動作 | 時間 |
| --- | --- | --- |
| `DynamicAffineSequence<Mod>()` / `DynamicAffineSequence<Mod>(values)` | 空列または `std::span<const std::uint32_t>` から構築する。 | $O(n+1)$ |
| `size()` / `empty()` | 要素数を返す／空か判定する。 | $O(1)$ |
| `reserve(n)` | $n$ 要素を想定してブロック用の領域を予約する。 | 再確保時は保持しているブロックの数に比例 |
| `insert(pos,value)` | `pos` の直前に挿入する。末尾に挿入するときは `pos == size()` を渡す。 | 償却 $O(1+\log(n+1))$ |
| `erase(pos)` | `pos` の要素を削除する。 | 償却 $O(1+\log(n+1))$ |
| `reverse(l,r)` | 区間の要素を逆順にする。 | 償却 $O(1+\log(n+1))$ |
| `apply(l,r,a,b)` | 区間の各要素 $x$ を $ax+b$ に置き換える。 | $O(1+\log(n+1))$ |
| `sum(l,r) const` | 区間和を `std::uint32_t` で返す。空区間の和は0。 | $O(1+\log(n+1))$ |
| `swap(other)` | 2つの列を入れ替える。 | $O(1)$ |

要素数と予約数の上限は `INT_MAX` です。検査が有効なら不正な位置と区間には `std::out_of_range` を投げます。保持領域は、これまでの最大要素数と最大予約数の和に比例します。コピーした列は元の列から独立し、ムーブ元は空列になります。

```cpp
const std::vector<std::uint32_t> initial{1, 2, 3};
sirkit::DynamicAffineSequence<> seq(initial);
seq.insert(1, 4);       // {1, 4, 2, 3}
seq.apply(0, 2, 2, 1);  // {3, 9, 2, 3}
seq.reverse(1, 4);      // {3, 3, 2, 9}
assert(seq.sum(0, 3) == 8);
```

[使用例](../Examples/dynamic_affine_sequence_example.cpp) ／ [Verify](../Verify/current/submissions/dynamic_affine_sequence.cpp)

[アルゴリズム解説](algorithms/dynamic_affine_sequence.md)
