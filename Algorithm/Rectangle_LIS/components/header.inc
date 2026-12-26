// SPDX-License-Identifier: CC0-1.0
// 参考（最初の値ごとのジャンプ列と分割位置、§2–3）: https://hexagonmath.org/2612.06589v1
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/rectangle_lis.md
//
// API一覧
// RectangleLISQuery{left,right,minimum,maximum}: 添字は 0 始まりの [left,right)、値は閉区間。
// rectangle_lis_lengths(values,queries): 各範囲に残った要素の狭義最長増加部分列の長さを入力順に返す。
// 値は符号付き 64 ビット。重複可。空範囲の答えは 0。添字は left<=right<=values.size()。
// 要素数 n、照会数 q、答えの総和 s、H=log(n+2) として O(nH³+qH²+q log(q+2)+sH+1) 時間。
// 作業領域は O((n+q+1)H²)。n は 2^30 以下。内部節点の番号は 32 ビットで、上限を超えると length_error。
// 値域を省くと全要素が対象。区間が空か minimum > maximum なら 0。元の列は変更しない。
