// SPDX-License-Identifier: CC0-1.0
// 参考（到達可能な成分をつなぐ考え方）: https://atcoder.jp/contests/ttpc2022/editorial/5121
// 参考（最短増加路の探索）: https://doi.org/10.1137/0202019
// 参考（スプレー木による動的木）: https://www.cs.cmu.edu/~sleator/papers/Self-Adjusting.htm
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/reachability_chain_cover.md
//
// API一覧
// minimum_reachability_chain_cover(n,edges): 有向グラフを最少個の到達可能性チェーンに分割する。
//   0始まりの辺(from,to)を受け、チェーンごとの頂点列を返す。先の頂点から後の頂点へ到達できる。
//   到達経路は別チェーンの頂点も通れる。自己ループ・多重辺・有向閉路可。
// minimum_reachability_chain_count(n,edges): チェーンを復元せず最少本数を返す。
// maximum_reachability_antichain(n,edges): 異なる2頂点間でどちら向きにも到達できない最大の頂点集合を返す。
// reachability_chain_certificate(n,edges): 最小被覆chainsと同じ大きさの最大反鎖antichainを一度に求める。
// 頂点数n、辺数m、強連結成分数c、縮約後の異なる辺数a。空グラフでは0本、反鎖も空。
// どの操作もO(n+m+1+(c+a)√c log(c+1))時間、O(n+m+1)領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
