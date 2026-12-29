# 長方形内の点数と順位の検索

[Orthogonal_Range_Index.cpp](../DataStructure/Orthogonal_Range_Index.cpp) は、平面上の点を一度登録すると、軸に平行な長方形に入る点を数えたり、その中で左から何番目かを指定して点を取り出したりできます。任意の中心から近い順に数えたときのチェビシェフ距離も求められます。

```cpp
using Index = sirkit::OrthogonalRangeIndex;
const std::vector<Index::Point> points{{5, 0}, {1, 2}, {1, 0}, {-3, 0}, {1, 0}};
const Index index(points);
const Index::Box box{1, 5, 0, 1};
auto n = index.count(box);                 // 3
auto id = index.kth_x(box, 1);            // 4
auto d = index.kth_linf_distance({0, 0}, 2); // 2
```

## 点を登録する

`Index::Point` は `std::pair<std::int64_t, std::int64_t>` で、順に $x,y$ 座標を表します。`Index(points)` は `std::vector<Index::Point>` を読み取り、入力順に0から点の番号を割り当てます。座標が同じでも別々の点です。点数が `INT_MAX` を超えると `std::length_error` を送出します。引数を省略すると空になります。

`size()` は点数、`empty()` は点がないかどうかを返します。入力を破棄しても索引は有効です。コピーは独立し、ムーブ元は空になります。

## count と kth_x

`Box{x_min, x_max, y_min, y_max}` は上下左右の境界をすべて含みます。省略した下限と上限には、それぞれ符号付き64ビット整数の最小値と最大値を使います。例えば `Box{1, 5}` では $y$ 座標を制限しません。どちらかの軸で下限が上限を超えたら空です。

- `count(box)` は長方形内の点数を `std::size_t` で返します。
- `kth_x(box, k)` は長方形内の点を $x$ の小さい順に並べたとき、0始まりで `k` 番目の点の入力番号を `std::optional<int>` で返します。同じ $x$ の点は入力順です。`k >= count(box)` なら `std::nullopt` を返します。

例の長方形に入る点の番号は左から順に2、4、0です。点1は上の境界を越えています。

## kth_linf_distance

`kth_linf_distance(center, k)` は全点を対象に、`center` との座標差の絶対値のうち大きいほうを距離として使います。距離を小さい順に並べたときの0始まりで `k` 番目を `std::optional<std::uint64_t>` で返します。`k >= size()` なら `std::nullopt` です。`kth_x` と `kth_linf_distance` はどちらも `k` を `std::size_t` で受け取ります。

例で原点からの距離を並べると1、1、2、3、5です。マンハッタン距離を求めたい場合は、全点と中心を $(x+y,x-y)$ に変換してから使えます。和と差が符号付き64ビット整数に収まることを確認してください。

## 計算量

$n$ 点の構築は $O(1+n\log(n+1))$ 時間、領域は $O(n+1)$ ワードです。コピーも同じ上限に収まります。`size` と `empty` は $O(1)$、それ以外の照会は $O(\log(n+2))$ 時間です。距離の照会では中心を固定した正方形内の点数を最大64回調べます。

[使用例](../Examples/orthogonal_range_index_example.cpp) ／ [列の分割](../Verify/current/submissions/orthogonal_range_index.cpp) ／ [マンハッタン距離](../Verify/current/submissions/orthogonal_range_index_manhattan.cpp) ／ [Wavelet Matrix](wavelet_matrix.md)

[アルゴリズム解説](algorithms/orthogonal_range_index.md)
