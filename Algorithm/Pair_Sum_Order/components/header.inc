// SPDX-License-Identifier: CC0-1.0
// 参考（単調行列の選択）: https://doi.org/10.1016/0020-0190(85)90123-1
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/pair_sum_order.md
//
// API一覧
// PairSumOrder(values): i<jの和を扱う。PairSumOrder(left,right): 各列から一つ選んだ和を扱う。
// 各列はint64_tで長さはUINT32_MAX以下。同値も添字で区別。総要素数Nに対し構築O(N+1)時間・領域。
// size()/empty(): 組の総数と空判定。sorted_left()/sorted_right(): 昇順の入力列の参照。各O(1)。
// count_below(x)/count_at_most(x)/count_equal(x): x未満、以下、等しい和の個数。O(N+1)時間、O(1)追加領域。
// kth_smallest(rank)/kth_largest(rank): 昇順・降順のrank番目の和。最大64回の二分探索と範囲検査、O(1)追加領域。
// kth_smallest_fast(rank)/kth_largest_fast(rank): 単調行列と二分探索を使い分ける。O(N+1)時間・追加領域。
// sum_smallest(k)/sum_largest(k): 小さい方・大きい方からk組の合計。k=0なら0。O(N+1)時間・追加領域。
// 順位は1始まり。順位・個数が範囲外ならnullopt。返す値がint64_tに収まらないとoverflow_error。
// 個数は数学的な和で比較する。コピーは独立、移動元は空。
