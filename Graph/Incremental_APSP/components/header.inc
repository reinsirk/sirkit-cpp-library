// SPDX-License-Identifier: CC0-1.0
// 参考（最軽出辺による距離の上界）: https://arxiv.org/html/2612.38045v1
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/incremental_apsp.md
//
// API一覧
// IncrementalAPSPEdge{from,to,weight}: 0始まりの端点とuint32_tの非負重み。
// IncrementalAPSP(n,edges={},undirected=false): 初期の全点対最短距離を構築する。
//   最軽出辺（無向なら入力順で広げた全域森）だけで距離が決まればO(n²+m)時間、最悪O(n³+m)時間。
//   mは初期辺数。保持領域O(n²)。同じ端点の追加候補は最も軽い1本にまとめる。
// add_edge(from,to,weight): 辺を追加し、距離が縮み得る行と列を絞って更新する。最悪O(n²)。
//   無向なら両方向の候補を一度に求める。まとまった列は対応CPUでAVX2を使う。
//   既存の最短距離以上の重みならO(1)で無視する。辺の削除や重みの増加は扱わない。
// distance(from,to): int64_tの最短距離。到達不能ならnullopt。size(): 頂点数。ともにO(1)。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
#include <immintrin.h>
#endif


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
