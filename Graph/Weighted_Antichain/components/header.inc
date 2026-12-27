// SPDX-License-Identifier: CC0-1.0
// 参考（重み付き反鎖と最小カット）: https://atcoder.jp/contests/abc354/editorial/10045
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/weighted_antichain.md
//
// API一覧
// maximum_weight_antichain(weights,edges): どの2頂点も互いに到達できない頂点集合で、重みの和を最大化する。
// WeightedAntichain{weight,vertices}: 最大値と元の頂点番号の昇順列。複数解のうち1組。正の重みの頂点だけを選ぶ。
// weightsはint64_tの列。負の重み、空集合、自己辺、多重辺、有向閉路も可。最適値がint64_tを超えるとoverflow_error。
// edgesは0始まりの有向辺(from,to)の列。到達経路は選ばない頂点も通れる。頂点数n、辺数mは3n+m+2<=INT_MAX。
// 強連結成分を縮約後、頂点数c、辺数aのグラフからO(c+a)規模の最大流に帰着。追加領域O(n+m+1)。
// 鎖や入次数または出次数が高々1の森ならO(n+m+1)時間。一般にはO(n+m+1+Rc²(c+a))時間。
// 成分ごとの正の最大重みの総和をWとして、最大流は高々R=1+floor(W/(2^64-1))回。総和自体は計算しない。
