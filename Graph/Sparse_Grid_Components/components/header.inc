// SPDX-License-Identifier: CC0-1.0
// 参考（空きマスを長方形に分ける方法）: https://atcoder.jp/contests/abc413/editorial/13411
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/sparse_grid_components.md
//
// API一覧
// SparseGridComponents(height,width,obstacles={},diagonal=false): 障害物を除いた格子の連結成分を求める。
// 各辺は0以上のint。障害物はCell{row,column}の列。座標は0始まり。重複可。既定は上下左右、trueで斜めもつなぐ。
// height(), width(), component_count(): 高さ、幅、空きマスの連結成分数。各O(1)。
// component(r,c): 行優先で最初に現れる順の0始まりの成分番号。障害物なら-1。
// same(r,c,s,t): 2マスが空いていて同じ成分か。いずれもO(log(k+2))時間。
// component_size(id): 成分idに属するマス数をstd::int64_tで返す。O(1)。
// 障害物の入力数kは(INT_MAX-1)/3以下。構築はO((k+1)α(k+1))時間、O(k+1)領域。αは逆アッカーマン関数。
// 最初から空の盤面も可。コピーは独立し、ムーブ元は縦横0に戻る。
