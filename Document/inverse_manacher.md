# 回文半径から辞書順最小の列を復元

[Inverse_Manacher.cpp](../String/Inverse_Manacher.cpp) は、各位置を中心とする最長の回文の半径から、条件を満たす辞書順最小の非負整数列を求めます。奇数長と偶数長の一方だけを指定することもできます。

## 半径を指定して復元する

```text
std::optional<std::vector<int>> sirkit::inverse_manacher(
    std::span<const int> odd, std::span<const int> even = {});
```

列の長さを $n$ とし、位置を0から数えます。指定する配列には[回文半径](manacher.md) の `PalindromeRadii` が返す `odd` と `even` をそのまま使えます。

| 指定 | 中心 | 半径 $r$ の数え方 | 最長回文の半開区間 |
| --- | --- | --- | --- |
| `odd[i]` | 位置 $i$ | 中心を含めて片側の長さを数える | $[i+1-r,i+r)$ |
| `even[i]` | 位置 $i-1$ と $i$ の間 | 回文の長さの半分を取る | $[i-r,i+r)$ |

例えば、長さ5の奇数回文の半径は3、長さ4の偶数回文の半径は2です。`even[0]` は先頭の直前なので必ず0です。

空の配列を渡した側には条件を課しません。次の例で `odd` だけを指定すると、両端の値が異なれば十分です。`even` だけを指定すると、隣同士の値が異なればよく、両端は同じ値にできます。

```cpp
const std::vector<int> odd{1, 1, 1};
const std::vector<int> even{0, 0, 0};
const auto a = sirkit::inverse_manacher(odd);       // {0, 0, 1}
const auto b = sirkit::inverse_manacher({}, even);  // {0, 1, 0}
const auto c = sirkit::inverse_manacher(odd, even); // {0, 1, 2}
```

戻り値の列は元の位置の順に並び、各要素は0以上 $n$ 未満です。値の種類数に上限を設ける必要はありません。両方の引数が空なら、空の列を格納した `std::optional` を返します。

指定した半径を同時に満たせないときは `std::nullopt` を返します。例えば `odd = {1, 1, 1}` と `even = {0, 1, 1}` の場合、隣同士がすべて等しくなり、長さ3の回文を禁じる条件に反します。

[ABC349 G](https://atcoder.jp/contests/abc349/tasks/abc349_g) では奇数長の半径から中心を除いて数えます。入力の各値に1を足して `odd` に渡し、復元できたら答えの各値に1を足して正整数列にします。

### 制約と例外

- 空でない配列の要素数が $n$ です。両方が空でなく、要素数が異なる場合は `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると、この検査だけを省略します。
- $n$ が `INT_MAX` 以上なら `std::length_error` を送出します。
- 半径は奇数長なら $1\le r\le\min(i+1,n-i)$、偶数長なら $0\le r\le\min(i,n-i)$ です。範囲外の半径も復元不可能として `std::nullopt` を返します。

### 計算量

時間は $O(n+1)$ です。復元する列に $O(n)$、そのほかに $O(1)$ の領域を使います。

[使用例](../Examples/inverse_manacher_example.cpp) ／ [Verify](../Verify/current/submissions/inverse_manacher.cpp)

[アルゴリズム解説](algorithms/inverse_manacher.md)
