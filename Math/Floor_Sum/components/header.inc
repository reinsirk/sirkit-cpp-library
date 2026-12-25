// SPDX-License-Identifier: CC0-1.0
// 参考: https://nyaannyaan.github.io/library/math/floor-sum.hpp
// API仕様: https://atcoder.github.io/ac-library/production/document_ja/math.html
// 参考（一般化floor sumの応用）: https://atcoder.jp/contests/abc402/editorial/12688
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/floor_sum.md
//
// API一覧
// sum_floor_linear(n,m,a,b): i=0..n-1 の floor((a*i+b)/m) の総和。a,bは負でもよい。
// 0<=n<2^32、1<=m<2^32。ACLと同じく結果は2^64を法とする符号付き64ビット値。
// min_of_mod_of_linear(n,m,a,b): i=0..n-1 の (a*i+b) mod m の最小値。1<=n<2^32。
// 両方ともO(log(m+1))時間・O(1)領域。検査有効時、n,mが範囲外ならstd::invalid_argument。
