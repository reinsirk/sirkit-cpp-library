// SPDX-License-Identifier: CC0-1.0
// 参考（包除原理で頂点対を消去）: https://arxiv.org/abs/1107.4466
// 参考（固定頂点対と交互閉路）: https://judge.yosupo.jp/submission/419483
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/hafnian.md
//
// API一覧
// hafnian(matrix): 対称行列の上三角から、完全マッチングごとの辺重みの積を合計する。
// N×Nのvector<vector<T>>で、N<=40。対角・下三角の値は参照しない。N=0は1、奇数なら0。
// 可換環Tの加減乗算を使う。O(N²・2^(N/2))回のT演算、O(N^4)領域。
// hafnian_mod_998244353(matrix): uint32_tの行列から法998244353で同じ和を求める。
// N<=40。O(N²・2^(N/2))時間、O(N・2^(N/2))領域。重みは法で正規化する。
