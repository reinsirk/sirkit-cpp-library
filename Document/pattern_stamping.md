# スタンプで文字列を作る

何も書いていない列から始めて、同じスタンプで連続区間を何度でも上書きします。目標の文字列が作れるか調べ、可能なら押す順番を求めます。

## `pattern_stamping_order(target, stamp)`

返り値は `std::optional<std::vector<std::size_t>>` です。作れる場合はスタンプを押す位置を実行順に返します。各位置は0始まりです。作れない場合は `std::nullopt`、`target` が空なら空の操作列になります。

引数はどちらも `std::string_view` です。`target` は作りたい文字列、`stamp` は一度に書き込む文字列です。文字はバイト単位で比較し、途中のゼロバイトも扱えます。

毎回、スタンプの全体が列に収まる位置に押します。`target` が空でないとき、`stamp` が空か `target` より長ければ作れません。押し方が複数あれば、そのうち一つを返します。最少回数の保証はありません。

目標長を $n$ とすると、操作数は高々 $n$ 回です。判定と操作列の復元を合わせて $O(n+1)$ 時間、$O(n+1)$ 領域を使います。

## 使用例

`AB` から `ABAAB` を作る例です。開始位置を 0、2、3 の順に選べます。最後の操作で、位置 3 の `B` を `A` に上書きします。

```cpp
constexpr std::string_view target = "ABAAB";
constexpr std::string_view stamp = "AB";
const auto order = sirkit::pattern_stamping_order(target, stamp);
assert(order);
std::string result(target.size(), ' ');
for (const auto position : *order)
{
    result.replace(position, stamp.size(), stamp);
}
assert(result == target);
```

[実装](../String/Pattern_Stamping.cpp)・[使用例の全体](../Examples/pattern_stamping_example.cpp)・[Verify](../Verify/current/submissions/pattern_stamping.cpp)

[アルゴリズム解説](algorithms/pattern_stamping.md)
