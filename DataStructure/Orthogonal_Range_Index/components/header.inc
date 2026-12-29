// SPDX-License-Identifier: CC0-1.0
// 参考（直交範囲の分割）: https://atcoder.jp/contests/abc324/editorial/7422
// 参考（距離による絞り込み）: https://atcoder.jp/contests/abc233/editorial/3168
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/orthogonal_range_index.md
//
// API一覧
// OrthogonalRangeIndex(points={}): 平面上の点を静的に索引化する。Pointはint64_tの組(x,y)。重複も1点ずつ数える。
// size(), empty(): 点数、空であるか。各O(1)。n点はINT_MAX個以下。コピーは独立しムーブ元は空。
// Box{x_min,x_max,y_min,y_max}: 各軸で下限と上限を含む。省略時は全範囲。下限が上限を超えたら空。
// count(box): 長方形内の点の個数。kth_x(box,k): x昇順、同じxでは入力順でk番目の入力添字。
// kth_linf_distance(center,k): 全点を中心からのチェビシェフ距離で並べたときのk番目の距離(uint64_t)。
// kと添字は0始まり。該当する点がなければnullopt。各照会は固定長整数でO(log(n+2))時間。
// 構築とコピーはO(1+n log(n+1))時間、O(n+1)ワード。距離照会で正方形内の点数を調べるのは高々64回。
