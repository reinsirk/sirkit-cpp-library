// SPDX-License-Identifier: CC0-1.0
// 参考（Verify問題）: https://atcoder.jp/contests/dp/tasks/dp_e
// 参考（Verify問題）: https://yukicoder.me/problems/no/626
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/knapsack.md
//
// API一覧
// KnapsackItem {weight, value, count=1}: 重さ、非負の価値、選べる個数の上限。重さ0も可。
// maximize_knapsack(capacity,items): 合計重量capacity以下の最大価値を返す。
// maximize_exact_knapsack(target,items): 合計重量targetの最大価値。作れなければnullopt。
// 途中で作れる選択の価値の総和はint64_tに収める。超過はoverflow_error。
// 容量Wと品目数nに対して両方ともO((n+1)(W+1))時間・O(W+1)領域。
