// SPDX-License-Identifier: CC0-1.0
// 参考（単調行列の選択）: https://doi.org/10.1016/0020-0190(85)90123-1
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/pair_product_order.md
//
// API一覧
// PairProductOrder(values): i<jの積を扱う。PairProductOrder(left,right): 各列から一つ選んだ積を扱う。
// 各列はint64_tで長さはUINT32_MAX以下。同値も添字で区別。総要素数nに対し構築O(n+1)時間・領域。
// size()/empty(): 組の総数と空判定。O(1)。コピーは独立、移動元は空。
// count_below(x)/count_at_most(x)/count_equal(x): 数学的な積がx未満、以下、等しい組数。O(n+1)時間、O(1)追加領域。
// kth_smallest(rank)/kth_largest(rank): 昇順・降順のrank番目の積。二分探索でO(64(n+1))時間、O(1)追加領域。
// kth_smallest_fast(rank)/kth_largest_fast(rank): 単調行列と二分探索を使い分ける。最悪O(n+1)時間・追加領域。
// 順位は全て1始まり。範囲外ならnullopt。選んだ積がint64_tの範囲外ならoverflow_error。
