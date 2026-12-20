# 順列の強区間分解木

順列で、位置と値の両方が連続する区間を共通区間と呼びます。ほかの共通区間との関係が常に包含か互いに素になる区間が強区間です。各強区間を、それを含む最小の強区間と結んで木にします。

```cpp
const std::array permutation{0, 2, 1, 3};
auto tree = sirkit::common_interval_decomposition(permutation);
// 根 [0,4) の子は [0,1)、[1,3)、[3,4)。中央の子は降順。
for (const auto &node : tree)
{
    if (node.parent == 0)
    {
        std::cout << node.left << ' ' << node.right << '\n';
    }
}
```

## `common_interval_decomposition`

```text
std::vector<CommonIntervalNode> common_interval_decomposition(std::span<const int> permutation);
```

`0` から `N-1` を1回ずつ含む `int` の順列を渡します。戻り値は `std::vector<CommonIntervalNode>` で、根の添字は `0` です。親が子より先に現れ、兄弟は左から順に並びます。子孫も間に入るため、直下の子を探すには例のように `parent` を調べます。空列の結果は空です。通常版で範囲外や重複値を渡すと `std::invalid_argument` を送出します。節数の上限 $2N-1$ が `int` に収まらない場合は `std::length_error` です。

| メンバー | 意味 |
| --- | --- |
| `left, right` | 位置の半開区間 `[left, right)` |
| `value_begin, value_end` | 値の半開区間 `[value_begin, value_end)` |
| `parent` | 親の添字。根では `-1` |
| `kind` | 1要素なら `leaf`。子の値区間が昇順なら `increasing`、降順なら `decreasing`、それ以外なら `prime` |

順列の要素数を $N$ とすると、時間・領域はともに $O(N)$ です。右から左へ共通区間の候補をまとめ、同じ向きの線形節が親子になっている部分を一つの節にまとめます。

[使用例](../Examples/common_interval_decomposition_example.cpp) ／ [Verify](../Verify/current/submissions/common_interval_decomposition_tree.cpp) ／ [原論文](https://arxiv.org/abs/1309.7141)

[アルゴリズム解説](algorithms/common_interval_decomposition.md)
