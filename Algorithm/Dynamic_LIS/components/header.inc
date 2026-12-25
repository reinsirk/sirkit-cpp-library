// SPDX-License-Identifier: CC0-1.0
// 参考（ブロック間での末尾の伝播）: https://github.com/iwiwi/algorithm-proofs/tree/main/08-Fully-dynamic-longest-increasing-subsequences-with-near-square-root-update-time
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dynamic_lis.md
//
// API一覧
// DynamicLIS<T>(capacity): 長さの上限を決めて空の列を作る。Tはboolを除く64ビット以下の整数。
// DynamicLIS<T>(values,capacity): spanまたはvectorの初期列を使う。上限を省くと初期長。
// size()/empty()/capacity()/length(): 現在の長さ、空判定、上限、狭義LISの長さ。各O(1)。
// insert(i,x)/erase(i)/set(i,x): 0始まりでiの直前へ挿入・iを削除・iを置換。末尾への挿入も可。
// get(i)/values(): 位置iの値、列全体のコピー。上限をCとしてO(√(C+1))、O(size()+√(C+1))時間。
// CはINT_MAX/4以下。構築・領域はO((C+1)log²(C+2))以内、各編集は最悪O(√(C+1)log²(C+2))時間。
// コピーは独立、移動元は上限0の空列。編集途中でメモリ確保に失敗した場合も上限0の空列。
