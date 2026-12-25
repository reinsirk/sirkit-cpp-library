// SPDX-License-Identifier: CC0-1.0
// 参考: https://nyaannyaan.github.io/library/data-structure-2d/2d-cumulative-sum.hpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/prefix_sum.md
//
// API一覧
// PrefixSum: std::vectorを渡して要素型を推論できる。
// PrefixSum<T>(values={}): 長さNの配列から累積和を作る。時間・領域O(N)。空配列も可。
// PrefixSum<T>(n,value_at): i=0..n-1の順にvalue_at(i)を1回ずつ呼んで構築。O(n)領域。
// size(): 元の配列の要素数。O(1)。
// prefix(r): [0,r)の和。0<=r<=size()。O(1)。
// sum(l,r): [l,r)の和。0<=l<=r<=size()。O(1)。空区間の和は0。
// T{}は加法の単位元。累積和と差をTで表せること。
// 範囲外の問い合わせはstd::out_of_range。SKIP_RUNTIME_CHECKSで範囲検査を省く。
