// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dsu_on_tree.md
//
// API一覧
// DsuOnTree(parents): 頂点数 n<=INT_MAX の森を親配列から構築。頂点は0始まり、根の親は-1。
// DsuOnTree(intervals): 構築済みのSubtreeIntervalsから構築。どちらもO(n+1)時間・追加領域。
// size(): 頂点数。O(1)。
// run(add,remove,answer): add(u)で頂点を追加し、remove(u)でその頂点の分を取り消す。
// run_with_reset(add,reset,answer): 取り消しの代わりにreset()で集計全体を空にする。
//   どちらもanswer(v)ではvの部分木全体が登録済み。各頂点で1回呼び、順序は規定しない。
//   呼び出し前後は空。各コールバックがO(1)ならO(1+n log(n+1))時間、O(1)追加領域。
// 同梱のSubtreeIntervals: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/subtree_intervals.md


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
