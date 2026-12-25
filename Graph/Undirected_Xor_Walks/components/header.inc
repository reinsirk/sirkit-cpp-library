// SPDX-License-Identifier: CC0-1.0
// 参考（数学的構成）: https://atcoder.jp/contests/abc451/editorial/18047/print
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/undirected_xor_walks.md
//
// API一覧
// XorWalkEdge{from,to,weight}: 0始まりの頂点とuint64_tの辺重み。自己ループと多重辺も可。
// UndirectedXorWalks(n,edges): n頂点m辺の無向グラフ。64ビット固定でO(n+m+1)時間、O(n+1)領域。
//   頂点と辺は何度でも通れる。同じ頂点での空の歩道のXORは0。
// size()/empty()/component_count(): 頂点数、空判定、連結成分数。各O(1)。
// connected(u,v)/component_size(v)/xor_rank(v): 連結判定、成分の頂点数、閉じた歩道のXORの次元。各O(1)。
// min_xor(u,v)/max_xor(u,v): 歩道のXORの最小値と最大値。各O(1)。
// kth_xor(u,v,k): 異なるXORを小さい順に並べた0始まりのk番目。O(64)。範囲外はnullopt。
//   最小、最大、k番目はいずれも到達不能ならnullopt。attainable(u,v,x)はXORがxの歩道の有無。O(64)。
// pair_count(): 連結な頂点組u<vの総数。O(1)。以下はそのうち最小XORが条件を満たす組数。
// count_pairs_below(x)/count_pairs_at_most(x)/count_pairs_equal(x): x未満、以下、等しい組数。
// count_pairs_in(lo,hi): 閉区間[lo,hi]に入る組数。lo>hiなら0。各計数はO(64(n+1))時間、追加O(64)領域。
// 同梱のXorBasisとPairXorOrderは各原本のAPI一覧を参照。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
