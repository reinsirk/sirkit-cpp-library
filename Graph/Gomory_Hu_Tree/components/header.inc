// SPDX-License-Identifier: CC0-1.0
// 参考（Gusfield法）: https://doi.org/10.1137/0219009
// 参考（同梱の点二重連結成分）: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Graph/Low_Link.cpp
// 参考（同梱の最大流）: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Graph/Max_Flow.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/gomory_hu_tree.md
//
// API一覧
// GomoryHuEdge{from,to,weight=1}: 無向辺。頂点番号は[0,n)、容量は非負のstd::int64_t。多重辺・自己辺可。
// GomoryHuTree(n,edges): 全点対の最小カットを表す木を作る。非連結なら成分を重み0の辺で結ぶ。
// n頂点m辺。最大流を高々max(0,n-1)回解く。最大流以外はO(1+n(n+m))時間、領域はO(1+n log(n+1)+m)。
// 木・閉路・平行辺だけの成分は直接解く。大きな成分は関節点で分けて次数2の鎖を縮約する。
// 最小カット値がstd::int64_tの上限を超えたらoverflow_error。
// size()/edges(): 頂点数/木の辺のconst span。各辺は子から親へ向く。O(1)。
// min_cut(u,v): optional<GomoryHuCut{value,edge_id}>。最小値と切る木の辺番号。同値なら最小番号。u==vならnullopt。O(log(n+1))。
// cut_side(edge_id): その辺を切ったときのfrom側の頂点のconst span。O(1)。列挙は返した頂点数に比例。
// spanの有効期間は所有者の破棄・代入・移動まで。コピーは独立でO(1+n log(n+1))。移動構築はO(1)、移動元は0頂点。
// SKIP_RUNTIME_CHECKSで端点、辺番号、負容量の検査を除く。
//
// [同梱の点二重連結成分]
// UndirectedLowLink(n=0): n頂点、空の無向多重グラフ。頂点番号[0,n)。準備O(1)。
// add_edge(u,v): 無向辺を追加しsize_tの辺番号を返す。自己辺可。償却O(1)。reserve_edges(m): m辺予約。
// build(collect_blocks=false): 連結成分数を返す。反復DFSでO(n+m)時間・領域。追加後は再build。
// collect_blocks=trueなら点二重連結ブロックも求める。既定ではその領域確保・辺スタック処理を省く。
// size()/edge_count()/edge(id): 頂点数/辺数/端点pair。O(1)。component_count(): 連結成分数。build後O(1)。
// bridges()/articulation_points(): 橋の辺番号/関節点番号の昇順配列へのconst参照。build後O(1)。
// is_bridge(id)/is_articulation(v): 橋/関節点か。build後O(1)。平行辺は異なるIDとして扱う。
// two_edge_component_count(): 2辺連結成分数。build後O(1)。
// two_edge_component(v)/two_edge_components(): 橋を除いた成分番号/頂点群コピー。O(1)/O(n+m)。
// bridge_forest(): 2辺連結成分を頂点とした橋の森Graph。O(n+m)時間・領域。
// biconnected_edge_components(): 点二重連結ブロックの辺ID群へのconst参照。build(true)後O(1)。
// 自己辺は1辺だけの独立ブロックとする。孤立頂点は辺ブロックに含めない。
// biconnected_vertex_components(include_isolated=true): build(true)後、辺ブロックの頂点群と孤立点のコピー。O(n+m)。
// 成分番号・成分群やブロックの順序は規定しない。
// reset(n=0)/swap(other): 空のn頂点へ戻す/O(1)交換。コピーは独立所有、ムーブ元は空の未分解状態。
// 入力検査と結果有効性だけの状態はSKIP_RUNTIME_CHECKSで除く。結果参照は再build等で無効になる。
//
// [同梱の最大流]
// MaxFlowGraph<Cap=std::int64_t>()/MaxFlowGraph(n): 空/n頂点の有向グラフ。Capはbool以外の整数型。O(1)/O(n)。
// ACLと同じ呼び出し形式。自己辺・多重辺・逆向きの元辺を追加できる。
// add_edge(from,to,cap): 非負容量の元辺を追加し、追加順のint番号を返す。償却O(1)。
// edgeは{int from,to;Cap cap,flow;}。get_edge(int id)/edges(): 元辺のコピー/追加順の一覧。O(1)/O(m)。
// flow(s,t)/flow(s,t,flow_limit): 型の最大値/非負の指定上限まで追加で流し、追加量を返す。O(n+n²m)、作業領域O(n)。
// 同じ始点・終点で継続可能。総量がCap上限を越す場合は分けて呼び、累積値を十分広い型で保持する。
// min_cut(s): 残余グラフでsから到達可能な頂点のbool配列。O(n+m)時間・O(n)領域。最後まで流した後は最小カット。
// get_edge/edges/min_cutはACL形式の非const版に加えて、constオブジェクトからも同名で呼べる。
// change_edge(int id,new_cap,new_flow): 指定辺を0<=new_flow<=new_capへ変更。O(1)。流量保存は利用側で保証する。
// 追加機能: size()/edge_count()は頂点数int/元辺数size_tをO(1)で返す。reserve_edges(m)は位置表を予約。
// コピー構築/代入: 残余を独立所有しO(n+m)。移動構築はO(1)、移動元は空。代入は自身への参照を返す。
// reset(n=0): O(n+旧領域の破棄)で空のn頂点へ戻す。swap(other)はO(1)。代入にも旧領域の破棄費用が加わる。
// ACLのs!=tという制約外では、s==tを追加仕様として0にする。flow_limit==0も0。
// 反復Dinic法から必要に応じてpush-relabelへ切り替える。上限1は経路1本をBFSで探し、O(n+m)。
// 深い経路も再帰しない。入力検査はSKIP_RUNTIME_CHECKSで除くが、内部添字上限は維持。
// get/changeのidは[0,edge_count())。辺数はINT_MAX以下。継続flowで異なる端点を使う場合も流量保存が前提。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <new>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
