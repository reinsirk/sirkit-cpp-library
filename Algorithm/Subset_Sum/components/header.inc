// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/subset_sum.md
//
// API一覧
// subset_sum(values,target): 和がtargetになる部分集合の添字を昇順で1組返す。なければnullopt。
// valuesは非負整数。各添字を高々1回選ぶ。target=0では空集合。
// 64ビットごとの到達状態を使い、O(n(1+target/64)+target)時間・O(target+1)領域。
