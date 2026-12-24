// SPDX-License-Identifier: CC0-1.0
// 参考（変数ごとのTaylor展開）: https://www.cnblogs.com/zkyJuruo/p/18809573
// 参考（導関数を使う合成）: https://scrapbox.io/nachia-cp/%E5%A4%9A%E5%A4%89%E6%95%B0FPS_in_%E5%A4%9A%E9%A0%85%E5%BC%8F_O%28N%28log_N%29%5E2%29_%E6%99%82%E9%96%93%EF%BC%88zhoukangyang_%E3%81%AE%E3%83%96%E3%83%AD%E3%82%B0%E3%82%88%E3%82%8A%EF%BC%89
// 参考（Kinoshita–Liの合成）: https://arxiv.org/abs/2404.05177
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/multivariate_fps_composition.md
//
// API一覧
// multivariate_fps_compose(dimensions,outer,inner): 一変数多項式Fに多変数級数Gを代入し、各変数で打ち切る。
// dimensions[i] は変数iで残す次数の数。各幅は正、積Nは2^18以下。0変数ならN=1。
// outerはFの係数を定数項から並べた長さM≤2^18の列。空なら零。innerはGの係数N個。定数項は任意。
// Gと戻り値は第0変数の次数が最下位桁。入出力はuint32_tで、係数は998244353で割った余り。
// 変数の数をKとしてO(K+M log(M+1)+N log²(N+1))時間・O(M+N log(N+1))領域。
