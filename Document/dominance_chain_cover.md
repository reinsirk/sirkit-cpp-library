# 平面上の点の最小チェーン分割と最大反鎖

平面上の点を自由に並べ替え、$x$ 座標も $y$ 座標も減らない列（チェーン）に分けます。全点をちょうど1回ずつ使い、列の本数を最小にします。

```cpp
const std::array points{std::pair{1, 3}, std::pair{2, 1}, std::pair{2, 2}, std::pair{3, 4}};
const auto [chains, antichain] = sirkit::dominance_chain_certificate(points);
assert(chains.size() == 2 && antichain.size() == 2);
assert(sirkit::minimum_dominance_chain_count(points, true, false) == 3);
```

例えば $(1,3),(3,4)$ と $(2,1),(2,2)$ の2列に分けられます。$x$ 座標を狭義増加にすると $(2,1)$ と $(2,2)$ を別の列に入れる必要があり、最小本数は3になります。

## 座標と比較順

- `points` は `std::size(points)` で点数 $n$ を取得できる配列です。`points[i].first` が $x$ 座標、`points[i].second` が $y$ 座標です。
- `x_less` と `y_less` はそれぞれの座標の狭義弱順序を定めます。既定は昇順で、例えば `y_less` に `std::greater<>{}` を渡すと $y$ 座標を降順に並べます。
- `strict_x` と `strict_y` は対応する軸の比較を狭義にするかを指定します。`false` なら比較順で同値の座標を続けて使えます。重複点も別々に数え、両方が `false` なら同じ列に入れられます。
- 標準浮動小数点型の座標に NaN があると、通常版では `std::invalid_argument` を投げます。`SKIP_RUNTIME_CHECKS` を定義した場合は NaN を含めないでください。

入力は変更しません。点の参照と座標の比較にかかる時間を $O(1)$ とします。

## 最小本数だけを求める

```text
template <class Points, class XLess = std::less<>, class YLess = std::less<>>
std::size_t minimum_dominance_chain_count(
    const Points &points, bool strict_x = false, bool strict_y = false,
    XLess x_less = {}, YLess y_less = {});
```

指定した順序で全点を分けるのに必要な列の最小本数を返します。空の入力には0を返します。時間は $O(1+n\log(n+1))$、領域は $O(n+1)$ です。

## 分割と最大反鎖を復元する

```text
struct DominanceChainCertificate {
    std::vector<std::vector<std::size_t>> chains;
    std::vector<std::size_t> antichain;
};

template <class Points, class XLess = std::less<>, class YLess = std::less<>>
DominanceChainCertificate dominance_chain_certificate(
    const Points &points, bool strict_x = false, bool strict_y = false,
    XLess x_less = {}, YLess y_less = {});
```

`chains` は最小本数に分けた各列です。`antichain` はどの2点も同じ列に入れられない集合（反鎖）のうち、点数が最大のものです。1列には反鎖の点を高々1個しか含められないため、`chains.size() == antichain.size()` が最適性の証明になります。

どちらも元の点を0始まりの添字で表し、入力を破棄した後も使えます。解が複数ある場合はそのうち1つを返します。空の入力ではどちらも空です。時間は $O(1+n\log(n+1))$、領域は $O(n+1)$ です。

[実装](../Algorithm/Dominance_Chain_Cover.cpp)・[使用例](../Examples/dominance_chain_cover_example.cpp)・[ABC457 G の Verify](../Verify/current/submissions/dominance_chain_cover.cpp)・[有向グラフの到達可能性による分割](reachability_chain_cover.md)

[アルゴリズム解説](algorithms/dominance_chain_cover.md)
