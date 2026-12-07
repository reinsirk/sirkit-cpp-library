// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/wildcard_pattern_matching.md
//
// API一覧
// wildcard_pattern_matching(text, pattern): 各開始位置の一致をbool配列で返す。両側の*は1文字と一致。
// 入力は英小文字と*のみ。patternが長ければ空、patternが空なら全境界で一致。
// 長さは両入力とも2^19以下。範囲外はlength_error、通常版で対象外の文字はinvalid_argument。
// N=text.size(), M=pattern.size()。M<=32ならO(N+M+1)時間、一般にはO((N+M+1) log(N+M+2))時間。
// 不一致の列挙や比較で確定できる場合は線形時間。残りは巡回畳み込みで厳密に判定する。追加領域O(N+M+1)。
