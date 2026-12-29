// SPDX-License-Identifier: CC0-1.0
// 参考（値による分割と境界をまたぐ区間）: https://hexagonmath.org/pdf/2612.07732v1
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/capped_range_lis.md
//
// API一覧
// CappedRangeLIS<T,Strict=true>(values,limit): 整数列と長さの上限を指定する。limitは正のint。
// Tはboolを除く64ビット以下の整数。Strict=trueなら狭義増加、falseなら非減少。
// length(l,r): 半開区間[l,r)の最長増加部分列の長さと上限の小さい方。O(log²(n+2))時間。
// set(i,x): 位置iの値をxに置き換える。上限をtとして償却O((t+1)log³(n+2))時間。
// size()/empty()/limit()/get(i)/values()/length(): 要素数、空判定、上限、値、列の読み取り専用span、全体の長さ（上限付き）。各O(1)。
// 添字は0始まり。n<=INT_MAX/4。構築・コピーはO(1+n log²(n+2))時間、O(1+n log(n+2))領域。
// コピーは独立。移動元と更新中にメモリ確保に失敗した列は空で上限0。通常の更新後もspanは有効。
