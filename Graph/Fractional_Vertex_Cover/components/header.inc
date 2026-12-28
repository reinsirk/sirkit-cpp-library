// SPDX-License-Identifier: CC0-1.0
// 参考（二部グラフへの変換）: https://atcoder.jp/contests/abc461/editorial/21391
// 参考（同梱の二部マッチング）: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Graph/Bipartite_Matching.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/fractional_vertex_cover.md
//
// API一覧
// minimum_fractional_vertex_cover(n,edges): 最小分数頂点被覆と最大分数マッチングを一組返す。
// FractionalVertexCover{twice_size,twice_vertex,twice_edge}: 最適値、頂点順の被覆の重み、入力辺順のマッチングの重み。全て2倍した整数。
// fractional_vertex_cover_twice_size(n,edges): 最適値の2倍だけを返す。
// 無向辺の両端は[0,n)。多重辺と自己ループを許し、自己ループは同じ頂点に2回接続すると数える。
// n頂点m辺。両関数ともO((n+m+1)√(n+1))時間、O(n+m+1)領域。
//
// [同梱の二部マッチング]
// BipartiteMatching(left=0,right=0): 左0..left-1、右0..right-1を別々に番号付け。O(left+right)。
// add_edge(l,r): 左lと右rの辺を追加。多重辺可、償却O(1)。現在の対応は保ち最大性を無効化。
// reserve_neighbors(l,count): 左lの隣接列を予約。再確保時は次数に比例。neighbors(l): const span。
// maximum_pairs(left,right,edges): 辺列から一括で最大対応を求め、左番号順の組を返す。計算量はsolveと同じ。
// solve(): 現在の対応から最大マッチングへ拡張し、総本数を返す。
// 空の対応では両順序の貪欲法で非孤立の左頂点をすべて対応できれば確定し、それ以外は次数1の辺を先に確定する。
// 空の対応で最大次数2以下ならパス・サイクルをO(V+m)で解く。他は次数分布と非孤立頂点数で再割当の左右を選ぶ。
// 対応が空で次数1がなく、次数2の右頂点が多い場合は森を縮約してから解く。
// 総作業量が線形予算に達したら反復Hopcroft-Karp法へ進む。公開APIの左右番号は変えない。
// V=left+right、m=辺数としてO((V+m)*sqrt(V+1))時間・追加O(V+m)領域。最大性が既知ならO(1)。
// left_size()/right_size()/edge_count()/matching_size()/is_maximum()/empty(): O(1)。emptyは両頂点集合が空。
// match_left(l)/match_right(r): 対応先、未対応なら-1。left_matches()/right_matches(): const span。
// pairs(): 左番号順の対応辺をvectorで返す。O(left)時間・O(matching_size())領域。
// VertexSet{vector<int> left,right; size()}: 左右の頂点集合と合計件数。
// min_vertex_cover()/max_independent_set(): 最小頂点被覆/最大独立集合、O(V+m)時間・領域。
// 被覆・独立集合はis_maximum()==trueが前提。多重辺は本数に数えるが、対応・被覆の意味は同じ。
// clear_matching(): 辺を保ち対応を消す、O(V)。clear_edges(): 頂点数・容量を保ち辺と対応を消す、O(V+m)。
// reset(left=0,right=0)/clear(): 空の指定頂点数/0頂点へ戻す。swapはO(1)。コピーは独立、move元は0頂点。
// solveの作業領域確保は更新前に行い、確保失敗時は対応を維持。add_edge/reset/コピー代入にも強い例外保証。
// spanはreset/clear/代入で無効化。隣接spanは対応するadd_edge/reserveでも無効化し得る。
// SKIP_RUNTIME_CHECKSで端点・最大性の入力検査を除く。件数/内部添字の表現上限は維持する。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
