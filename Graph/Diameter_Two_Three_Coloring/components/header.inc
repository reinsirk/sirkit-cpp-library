// SPDX-License-Identifier: CC0-1.0
// 参考（直径2での3彩色、予測と多数決）: https://arxiv.org/abs/2612.30951
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/diameter_two_three_coloring.md
//
// API一覧
// three_coloring_diameter_two(n,edges,allowed={}): 直径2以下の無向グラフで隣り合う頂点を別の色にする。
// 頂点は0始まり。edgesは端点の組の列。allowed[v]の下位3ビットで色0,1,2を許可。省略時は全色。
// 彩色できれば各頂点の色の列、できなければnullopt。空グラフは空の列。平行辺可、自己辺は彩色不可。
// 決定的。L=log(n+2)として(n+m+1)*2^O(L^3)時間、O(n*L^2+m+1)領域。直径は事前条件。
