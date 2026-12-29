# 区間内の部分集合 XOR の 2 乗和

整数列の要素を 1 個ずつ置き換えながら、指定した区間の添字を選ぶすべての方法について、選んだ値の XOR の 2 乗和を求めます。

たとえば `{1, 2}` から選ぶと、XOR は空集合も含めて `0, 1, 2, 3` の 4 通りです。2 乗和は $0+1+4+9=14$ です。2 番目の値を `1` に変えると、片方だけを選ぶ方法が 2 通りあるので、答えは $0+1+1+0=2$ になります。

## 使い方

`sirkit::SubsetXorSquareRange<Bits, Mod>` に `std::span<const std::uint32_t>` を渡します。構築後は元の列を破棄できます。添字は 0 から始まります。

- `Bits` は 1 以上 32 以下のビット幅です。既定値は 30 です。初期値と更新後の値はすべて $2^{\mathrm{Bits}}$ 未満とします。
- `Mod` は正の `std::uint32_t` で、既定値は 998244353 です。偶数や 1 でも使えます。

| 操作 | 結果 | 時間計算量 |
| --- | --- | --- |
| `size()` / `empty()` | 列の長さ / 空かどうか | $O(1)$ |
| `get(i)` | 添字 `i` の値 | $O(1)$ |
| `set(i, x)` | 添字 `i` の値を `x` に置き換える | $O(B\log(n+1))$ |
| `sum_squares(l, r)` | 半開区間 `[l, r)` の 2 乗和を `Mod` で割った余り | $O(1+B\log(n+1))$ |

$n$ は列の長さ、$B$ はビット幅です。構築時間と使用する領域はともに $O(1+nB)$ です。空の列も作れます。空区間の答えは 0 です。`get` と `sum_squares` は `std::uint32_t` を返します。

通常版では、値がビット幅に収まらないと `std::invalid_argument`、添字が範囲外のときや $0\le l\le r\le n$ を満たさないときは `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義した場合は、呼び出し側でこれらの条件を満たしてください。

[使用例](../Examples/subset_xor_square_range_example.cpp) ／ [Verify](../Verify/current/submissions/subset_xor_square_range_yuki3792.cpp)

[アルゴリズム解説](algorithms/subset_xor_square_range.md)
