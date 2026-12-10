# 各頂点から出発して戻る最短距離

有向グラフの各頂点について、1本以上の辺を通って出発点に戻る歩道の最小の重みを求めます。

## directed_return_distances

```text
std::vector<std::optional<std::uint64_t>> directed_return_distances(
    int n, std::span<const ReturnDistanceArc> edges);
```

`ReturnDistanceArc{from, to, weight}` の端点は0始まりで、重みは `std::uint64_t` です。自己ループ・多重辺・重み0も使えます。答えは頂点順です。有効な最短距離は0も取り得ます。1本以上通って戻れない場合や最短距離が型の範囲に収まらない場合は、その頂点の答えが `std::nullopt` です。

強連結成分 $c$ の頂点数・内部辺数を $n_c,m_c$ とすると、最悪 $O(1+n+m+\sum_c n_c m_c\log(m_c+1))$ 時間・$O(n+m+1)$ 領域です。成分が単一の有向閉路なら、一周の長さをその成分で共用します。

## 使用例

```cpp
const std::array edges{
    sirkit::ReturnDistanceArc{0, 1, 4},
    sirkit::ReturnDistanceArc{1, 0, 6},
    sirkit::ReturnDistanceArc{1, 1, 0},
};
const auto distance = sirkit::directed_return_distances(3, edges);
assert(distance[0] == 10 && distance[1] == 0 && !distance[2]);
```

頂点0からは1を経由して戻り、頂点1には長さ0の自己ループがあります。頂点2は孤立しているので戻る歩道がありません。

[使用例](../Examples/directed_return_distances_example.cpp)・[Verify](../Verify/current/submissions/directed_return_distances.cpp)

[アルゴリズム解説](algorithms/directed_return_distances.md)
