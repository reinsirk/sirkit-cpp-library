// SPDX-License-Identifier: CC0-1.0
// 参考（Johnson 法）: https://doi.org/10.1145/321992.321993
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/johnson_shortest_paths.md
//
// API一覧
// JohnsonShortestPaths(n,edges): 有向グラフを前処理する。コピー構築は O(1+n+m)、移動構築は O(1)。
// size() は頂点数、has_negative_cycle() はグラフ全体での負閉路の有無。各 O(1)。
// distances(source): 始点から各頂点への距離を optional<int64_t> の列で返す。未到達は nullopt。負閉路があれば domain_error。
// n 頂点 m 辺。内部に負辺を持つ強連結成分 C の頂点数と内部辺数を n_C, m_C とする。
// 構築 O(1+n+m+Σ n_C m_C) 時間、O(1+n+m) 領域。1 始点 O(n+m log(m+1)) 時間。
// JohnsonEdge{from,to,weight}: 0始まりの端点と int64_t の重み。自己辺・多重辺可。
// for_each_johnson_distance_row(n,edges,on_row): 全点対の最短距離を始点順に1行ずつ渡す。
//   on_row(source, span<const optional<int64_t>>) の span は呼び出し中だけ有効。未到達はnullopt。
//   負閉路があれば on_row を呼ばず false。それ以外は true。
//   重みの絶対値は INT64_MAX/(4 max(1,n)) 以下。負辺可。
//   時間 O(1+n(n+m log(m+1)))（コールバックを除く）、追加領域 O(n+m)。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
