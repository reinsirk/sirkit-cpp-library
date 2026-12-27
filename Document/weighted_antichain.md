# 到達可能性で決まる最大重み反鎖

有向グラフで、どちら向きにも道がない頂点の組だけを選び、選んだ頂点の重みの和を最大にします。このように、選んだどの 2 頂点も到達可能性で比較できない集合を反鎖と呼びます。

例えば、ある仕事を終えると次に進める仕事へ辺を張ります。前後関係のない仕事を組み合わせて、利益を最大にしたいときに使えます。途中に利益が負の仕事があっても、道があれば両端の仕事は同時に選べません。

## 使い方

```cpp
const std::vector<std::int64_t> weights{3, 6, 2, 7, -1, 10};
const std::vector<std::pair<int, int>> edges{
    {0, 1}, {1, 0}, {1, 4}, {2, 4}, {3, 4}, {4, 5}
};
const auto result = sirkit::maximum_weight_antichain(weights, edges);
// result.weight は 15。result.vertices は {1, 2, 3}。
```

頂点 0 と 1 は互いに行き来できるので、重い方の 1 を選びます。頂点 5 へは 1、2、3 のどこからでも 4 を経由して行けます。5 だけを選ぶと重みは 10 です。1、2、3 の間には道がないため、3 個を選ぶと $6+2+7=15$ になります。

## maximum_weight_antichain

```cpp
sirkit::WeightedAntichain maximum_weight_antichain(
    const std::vector<std::int64_t>& weights,
    const std::vector<std::pair<int, int>>& edges);
```

頂点は 0 始まりで、`weights[i]` が頂点 `i` の重みです。`edges` の各組 `{u, v}` は `u` から `v` への辺を表します。自己辺、多重辺、有向閉路を許します。入力は変更しません。

戻り値 `WeightedAntichain` は次の 2 つの値を持ちます。

| メンバー | 型 | 内容 |
| --- | --- | --- |
| `weight` | `std::int64_t` | 重みの和の最大値 |
| `vertices` | `std::vector<int>` | 最大値を達成する頂点集合を元の頂点番号の昇順に並べた列 |

複数の解があれば、正の重みの頂点だけを選ぶ解を一つ返します。空集合も選べるので、頂点がない場合や正の重みがない場合の答えは 0 と空列です。

## 制約と例外

頂点数を $n$、辺数を $m$ とします。頂点番号が範囲外なら通常版は `std::out_of_range` を送出します。この検査は `SKIP_RUNTIME_CHECKS` で省略できます。

$3n+m+2$ が `INT_MAX` を超えると `std::length_error`、最適値が `std::int64_t` に収まらないと `std::overflow_error` です。全頂点の重みの和は 64 ビットを超えても構いません。

## 計算量

強連結成分を縮約した後の頂点数を $c$、辺数を $a$ とします。縮約したグラフが鎖、または各頂点の入次数が高々 1 の森か、出次数が高々 1 の森であれば $O(n+m+1)$ 時間です。

一般の場合は頂点数 $2c+2$、辺数が高々 $3c+a$ のグラフで[最大流](max_flow.md)を求めます。各成分から正の重みの最大値を一つずつ取った総和を $W$ とし、$R=1+\lfloor W/(2^{64}-1)\rfloor$ とおきます。最大流の呼び出しは高々 $R$ 回なので、全体で $O(n+m+1+R c^2(c+a))$ 時間です。いずれも追加領域は $O(n+m+1)$ です。

[本体](../Graph/Weighted_Antichain.cpp)・[使用例](../Examples/weighted_antichain_example.cpp)・[AtCoder Verify](../Verify/current/submissions/weighted_antichain.cpp)

[アルゴリズム解説](algorithms/weighted_antichain.md)
