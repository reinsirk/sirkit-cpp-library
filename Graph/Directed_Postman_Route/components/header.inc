// SPDX-License-Identifier: CC0-1.0
// 参考（有向グラフの次数補正と終点の自由選択）: https://atcoder.jp/contests/abc486/editorial/29661
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/directed_postman_route.md
//
// API一覧
// DirectedPostmanEdge{from,to,weight}: 0始まりの有向辺。非負のint64_t重み。自己辺・多重辺可。
// minimum_directed_postman_plan(n,edges,start=0,finish=-1): 全辺を1回以上通る最小費用の歩道を求める。
//   finish=-1なら終点自由、始点と同じ値なら閉路。歩道がなければnullopt。
//   DirectedPostmanPlan{cost,finish,traversals} のtraversalsは各入力辺の通過回数。
// minimum_directed_postman_route(n,edges,start=0,finish=-1): 同じ条件で歩道も復元する。
//   DirectedPostmanRoute{cost,vertices,edge_ids} は総費用、頂点列、通った順の入力辺番号列。
//   n>=1。頂点数nと辺数mはそれぞれINT_MAX-2以下。費用計算がint64_tを超えるとoverflow_error。
//   供給点または需要点が一つなら最短路探索1回。一般に増流A回でO((A+1)(n+m)log(n+m+1))時間、O(n+m)領域。復元には歩道長に比例する時間と領域を加える。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
