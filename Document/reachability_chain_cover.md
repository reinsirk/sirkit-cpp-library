# 到達可能性で分ける最小チェーン被覆

有向グラフの頂点を、前から後ろへ順に到達できる列（チェーン）に分けます。
各頂点をちょうど1列に入れ、列の本数を最小にします。
2頂点をつなぐ経路は、別の列の頂点を通っても構いません。
[本体](../Graph/Reachability_Chain_Cover.cpp)

## 共通の引数

- `n` は頂点数です。頂点番号は `0` 以上 `n` 未満です。
- `edges` は有向辺 `(出発点, 到着点)` を並べた配列です。自己ループ、多重辺、閉路も扱えます。
- `n < 0` なら `std::length_error`、検査が有効な場合は範囲外の頂点番号に対して `std::out_of_range` を送出します。
- 入力は変更しません。返す列は結果が所有します。最適解が複数ある場合、どの解を返すかは未指定です。

辺数を $m$、強連結成分数を $c$、成分間を結ぶ異なる有向辺の数を $a$ とします。

## 最小本数のチェーンに分ける

```text
std::vector<std::vector<int>> minimum_reachability_chain_cover(
    int n, std::span<const std::pair<int, int>> edges)
```

各チェーンの頂点番号を到達できる順に返します。隣り合う2頂点の間に直接の辺は不要です。
`n == 0` なら空の列を返します。

時間は $O(n+m+1+(c+a)\sqrt{c}\log(c+1))$、領域は $O(n+m+1)$ です。

## 最小本数だけを求める

```text
int minimum_reachability_chain_count(int n, std::span<const std::pair<int, int>> edges)
```

チェーンを復元せずに本数を返します。`n == 0` なら `0` です。

時間は $O(n+m+1+(c+a)\sqrt{c}\log(c+1))$、領域は $O(n+m+1)$ です。

## 互いに到達できない頂点をできるだけ多く選ぶ

```text
std::vector<int> maximum_reachability_antichain(
    int n, std::span<const std::pair<int, int>> edges)
```

どの2頂点もどちら向きにも到達できない集合（反鎖）のうち、頂点数が最大のものを1つ返します。
同じ強連結成分から選ぶのは高々1頂点です。`n == 0` なら空です。

時間は $O(n+m+1+(c+a)\sqrt{c}\log(c+1))$、領域は $O(n+m+1)$ です。

## 最小被覆と最大反鎖を一緒に求める

```text
ReachabilityChainCertificate reachability_chain_certificate(
    int n, std::span<const std::pair<int, int>> edges)
```

1回の探索結果から次の2つを返します。`n == 0` なら両方とも空です。

- `std::vector<std::vector<int>> chains` は最小本数のチェーン被覆です。
- `std::vector<int> antichain` は最大反鎖です。`antichain.size() == chains.size()` が成り立ちます。

1本のチェーンには反鎖の頂点を高々1個しか入れられません。
この等式を確かめると、得られた被覆の本数をこれ以上減らせないことが分かります。

時間は $O(n+m+1+(c+a)\sqrt{c}\log(c+1))$、領域は $O(n+m+1)$ です。

## 使用例

```cpp
const std::array edges{std::pair{0, 2}, std::pair{1, 2}, std::pair{2, 3}, std::pair{2, 4}};
const auto proof = sirkit::reachability_chain_certificate(5, edges);
assert(proof.chains.size() == 2);
assert(proof.antichain.size() == 2);
```

例えば `{0, 2, 3}` と `{1, 4}` に分けられます。`1` から `4` へは別の列の `2` を通れます。
一方、`0` と `1` の間にはどちら向きの経路もないので、1列にはできません。

[実行できる例](../Examples/reachability_chain_cover_example.cpp)・[色分けのVerify](../Verify/current/submissions/reachability_chain_cover.cpp)・[本数だけを求めるVerify](../Verify/current/submissions/product_name_chain_cover.cpp)

[アルゴリズム解説](algorithms/reachability_chain_cover.md)
