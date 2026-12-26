// SPDX-License-Identifier: CC0-1.0
// 参考（整列後の探索）: https://people.csail.mit.edu/virgi/6.s078/papers/gajovermars.pdf#page=5
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/three_sum.md
//
// API一覧
// three_sum_indices(values,target=0): 和がtargetになる異なる3添字を0始まりの昇順で1組返す。なければnullopt。
// has_three_sum(values,target=0): そのような組の有無を返す。値と目標はint64_t。途中の和に制約はない。
// n要素、異なる値d個で各O(n+d²+1)時間。値幅Wが2^22未満ならO(n+(W+1)log(W+2))時間でも抑えられる。
// 値幅は最大値と最小値の差。追加領域O(n+1)、畳み込みを使うときはさらにO(W+1)。入力は変更しない。
