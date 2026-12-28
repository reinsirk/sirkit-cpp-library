// SPDX-License-Identifier: CC0-1.0
// 参考（隣接区間の不一致数の分割）: https://atcoder.jp/contests/abc485/editorial/29023
// 同梱の接尾辞配列: String/Suffix_Array.cpp。SA-ISの原論文 https://doi.org/10.1109/DCC.2009.42
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/approximate_tandem_repeats.md
//
// API一覧
// adjacent_repeat_counts_by_period(sequence,k=0): 長さdの隣接する2区間で、対応する要素がちょうどkか所異なる出現数をdごとに返す。
// 長さnの添字アクセス可能な列、またはstring_view。n<=INT_MAX-2、k>=0。要素の<は狭義弱順序とし、その同値類を比較する。
// 戻り値は長さn/2+1のvector<int>。添字dは1..n/2、添字0は常に0。重なる出現も開始位置ごとに数える。
// 比較・添字アクセスがO(1)なら、O(1+(k+1)n log(n+1))時間、O(n+1)追加領域。
