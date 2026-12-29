// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/lexicographic_concatenation.md
// 参考（並べ替えの原理）: https://info.atcoder.jp/entry/algorithm_lectures/lex_min_string_concatenation
//
// API一覧
// lexicographic_concatenation_order(words): 連結結果が辞書順最小になる0始まりの添字の並びを返す。
// second_lexicographic_concatenation(words): 全順列の連結結果を重複も含めて数え、辞書順で2番目を返す。
// 2語未満なら長さを検査せずnulloptを返す。wordsはstring_viewの列。空文字列も扱い、符号なしバイト順で比べる。
// n語、総長LでO(n+L+1)時間、戻り値を除きO(n+1)領域。通常版では読み取る総長がINT_MAX-2を超えるとlength_error。
