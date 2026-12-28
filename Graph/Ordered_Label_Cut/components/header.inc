// SPDX-License-Identifier: CC0-1.0
// 参考（多値の最小カット）: https://atcoder.jp/contests/abc347/editorial/9671
// 参考（しきい値の制約）: https://atcoder.jp/contests/abc326/editorial/7475
// 参考（同梱の二値最適化）: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Graph/Project_Selection.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/ordered_label_cut.md
//
// API一覧
// OrderedLabelCut(counts): n個の変数を作る。変数iのラベルは[0,k_i)、k_i=counts[i]>=1。O(n)。
// T=Σ(k_i-1)はINT_MAX-2以下。Mは記録した費用の差分・定数・含意の総数。
// 費用関数は64ビット以下の符号付き整数を返し、同じ引数で同じ値を返す。追加中だけ呼び出す。
// add_unary(i,cost): 費用cost(x_i)を加える。償却O(k_i)。
// add_pairwise(i,j,cost): Monge条件を満たす費用cost(x_i,x_j)を加える。償却O(k_i k_j)。
// i==jなら対角成分だけを使う。償却O(k_i)。いずれも費用の評価は1回O(1)とする。
// add_absolute_difference(i,j,weight=1): 非負のweightと|x_i-x_j|の積を加える。償却O(k_i+k_j)。
// fix(i,label): x_iをlabelに固定。異なる値への再固定はdomain_error。O(1)。
// add_implication(i,a,j,b): x_i>=aならx_j>=bを強制。1<=a<k_i、1<=b<k_j。償却O(1)。
// solve() const: OrderedLabelCutResult{cost,labels}に最小費用と各変数で最小の最適ラベルを返す。矛盾はdomain_error。
// O(n+(T+2)^2(T+M+1))時間、O(n+T+M+1)領域。追加後も再計算できる。
// コピーは独立でO(n+M)。移動構築はO(1)、移動元は0変数。項の追加に失敗しても既存の項を保つ。
// 費用の分解に使う差分と最適値はstd::int64_tの範囲内。最小カットの有限辺の容量合計はUINT64_MAX未満。
// 中間和は128ビットで計算し、拡張整数を使えない場合やSIRKIT_FORCE_STANDARD_ARITHMETIC指定時は64ビット2語を使う。
// SKIP_RUNTIME_CHECKSで変数番号・ラベル・しきい値・Monge条件・負の重みの検査を除く。算術超過は例外。
//
// [TwoVariableSubmodularOpt]
// COSTは64bit以下の符号付き整数。true側を始点側とする最小カット。
// 分解途中の符号付きコスト・offsetもCOST範囲内が必要。
// 有限辺容量の総和はmake_unsigned_t<COST>の最大値未満。算術・容量超過は例外。
// V=補助頂点込み頂点数、E=辺数。追加は償却O(1)、集合項はO(|xs|)。
// ctor(n=0)/ctor(n,inf): n変数で構築。旧inf引数の値は不要(厳密制約は内部で表現)。
// init(n,inf=0)/clear(): 項を消去して再構築/変数数を維持して初期化、O(V+E)。clearは残る頂点の辺配列の領域を再利用、確保なし。
// add_single_cost(i,F,T): xi=false/trueのコストF/Tを追加。
// add_psp_constraint(i,j): xi=trueかつxj=falseを禁止。
// add_psp_penalty(i,j,C): xi=trueかつxj=falseに非負コストC。
// add_both_true_profit(i,j,P)/add_both_false_profit(i,j,P): 両方true/falseに非負利得P。
// add_submodular_function(i,j,A,B,C,D): FF/FT/TF/TTのコスト、B+C>=A+D。同一変数はA/Dのみ。
// add_all_true_profit(xs,P)/add_all_false_profit(xs,P): 全てtrue/falseに非負利得P。空集合も獲得、P=0は無操作。
// add_any_true_cost(xs,C)/add_any_false_cost(xs,C): 1個以上true/falseなら非負費用C。空集合は0、C=0は無操作。O(|xs|)。
// add_constant(C): 全割当に定数Cを加算、O(1)。
// force(i,value): xiをvalueに固定。矛盾はsolveでdomain_error。
// add_equality(i,j): xi=xjを強制。
// solve(): 最小コスト、Dinic法O(V^2 E)。再呼出しO(1)、追加後は残余網から再開。
// reconstruct(): 最適割当vector<bool>、未解決ならsolve後に復元、追加分O(n)。
// solve_with_assignment(): {最小コスト,最適割当}を返す。
// empty(): 変数数0ならtrue。O(1)。
// variable_count()/node_count()/edge_count(): 変数数/補助頂点込み頂点数/順方向辺数、O(1)。
// copy/move/swap(other)/swap(a,b): 独立コピー/移動(移動元は空の0変数)/定数時間交換。
// 項追加・init・コピー代入が失敗した場合は、項・変数数・最適値を変更しない（予約済み容量は変わり得る）。
// reserve_nodes(count): 補助頂点込みの頂点容量を予約、O(V)。辺容量の予約ではない。
// operator<<: 現在の順方向辺をfrom->to(flow/capacity)形式で出力、O(E)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
