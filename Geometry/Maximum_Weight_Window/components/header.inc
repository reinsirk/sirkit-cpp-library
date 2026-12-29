// SPDX-License-Identifier: CC0-1.0
// 参考（配置の条件と走査）: https://atcoder.jp/contests/abc327/editorial/7579
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/maximum_weight_window.md
//
// API一覧
// WeightedWindowPoint{x,y,weight}: 座標はint32_t、重みはint64_t。座標の重複と負の重みを許す。
// maximum_weight_window(points,width,height): 半開長方形に含まれる点の重みの和を最大化する。
// WeightedWindowMaximum{weight,left,bottom}: 最大値と左下の整数座標。どれもint64_t。空の入力では全て0。
// 幅と高さは正のuint32_t。点数nはINT_MAX/2以下、重みの絶対値の和はINT64_MAX以下。
// O(1+n log(n+1))時間、O(n+1)追加領域。SKIP_RUNTIME_CHECKSで幅と高さの検査を省く。
