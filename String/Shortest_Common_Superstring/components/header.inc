// SPDX-License-Identifier: CC0-1.0
// 参考（重なりと部分集合DP）: https://atcoder.jp/contests/abc343/editorial/9447
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/shortest_common_superstring.md
//
// API一覧
// shortest_common_superstring(words): 全ての語を連続部分文字列として含む最短の文字列を一つ返す。
// shortest_common_superstring_length(words): 同じ最短長をsize_tで返す。出力文字列の確保を省く。
// wordsはstring_viewの列。空の語・重複を含めて20語以下、合計UINT32_MAXバイト以下。
// Nは入力数、Sは合計長、Kは空・重複・他の語に含まれる語を除いた数。
// どちらもO(1+N+N*S+K^2*2^K)時間、O(1+S+N^2+K*2^K)領域。
// 対応するx86-64ではAVX2でDPを計算。SIRKIT_DISABLE_SIMDで専用経路を除外。
