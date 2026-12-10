# 2冪長の整列区間への分割

半開区間を、長さが2の冪で左端がその長さの倍数になる区間に分けます。区間数が最少の分割を求めるため、2冪単位で整列した領域しか扱えないときに使えます。

## dyadic_interval_cover

```text
template <std::integral Integer>
    requires (!std::same_as<Integer, bool>)
constexpr std::vector<std::pair<Integer, Integer>>
dyadic_interval_cover(Integer left, Integer right);
```

返す各組は `{区間の左端, 区間の右端}` です。半開区間なので右端は含みません。返される区間は左から順に並び、隣同士が重ならずに接します。両端は同じ整数型で、符号付き型なら負の座標も扱えます。`left == right` なら空列、`left > right` なら `std::invalid_argument` です。出力区間数を $k$ とすると $O(k+1)$ 時間・領域です。

## 使用例

```cpp
const auto parts = sirkit::dyadic_interval_cover(3, 9);
const std::vector expected{std::pair{3, 4}, std::pair{4, 8}, std::pair{8, 9}};
assert(parts == expected);
```

左端3では長さ2の区間を始められないので、最初は `[3, 4)` です。次の左端4は長さ4に整列しているため、そのまま `[4, 8)` を取れます。

[使用例](../Examples/dyadic_interval_cover_example.cpp)・[Verify](../Verify/current/submissions/dyadic_interval_cover_abc349_d.cpp)

[アルゴリズム解説](algorithms/dyadic_interval_cover.md)
