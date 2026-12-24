// SPDX-License-Identifier: CC0-1.0
// 参考（同伴行列と有理標準形）: https://cspages.ucalgary.ca/~eberly/Research/Papers/frobenius_report.pdf#page=2
// 参考（同梱の行列積）: https://doi.org/10.1007/BF02165411
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/matrix_power.md
//
// API一覧
// MatrixPowerMod<Mod>(a,k): 正方行列 a の k 乗を返す。0 乗は単位行列。
// MatrixPowerApplyMod<Mod>(a,k,v): 長さ n の列ベクトル v に a の k 乗を掛ける。
// a は n 次の Matrix<uint32_t>、v は span<const uint32_t>。全成分は Mod 未満。k は uint64_t。
// Mod は正の uint32_t（既定 998244353）。合成数も可。時間は最悪 O(1+n^3 log(k+2))、領域は O(1+n^2)。
// 2^30 以下の素数では、分解できた行列の累乗と全ベクトル照会が O(1+n^3+n^2 log(k+2)) 時間。
