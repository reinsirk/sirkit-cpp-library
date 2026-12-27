// SPDX-License-Identifier: CC0-1.0
// 参考（分割統治と畳み込み）: https://atcoder.jp/contests/abc213/editorial/2416
// 同梱の NTT: Math/NTT.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/convolution_recurrence.md
//
// API一覧
// ConvolutionTransition{from,to,kernel}: 状態 from から to へ、kernel 番の係数列で伝える。すべて 0 始まり。
// convolution_recurrence(base,kernels,transitions): 法 998244353 で連立漸化式を解く。
// x[v][t] は base[v][t] に、v への各遷移 (u,v,k) の x[u][t-d]*kernels[k][d-1] を d=1..t で足した値。
// base は同じ長さ T (0..2^23) の uint32_t 列 V 本。戻り値も同じ形。kernels は長さ自由の uint32_t 列 K 本。
// 係数の範囲外は 0。自己遷移・重複・係数列の共有可。遷移 M 本。空の入力も可。
// O(1+(V+K+M)(T+1)log^2(T+2)) 時間、O(1+(V+K)(T+1)+M) 領域。
