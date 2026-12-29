// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dynamic_steiner_subtree.md
//
// API一覧
// DynamicSteinerSubtree(n,edges,root=0): 頂点番号が0始まりの無向木。各辺は1回ずつ指定する。
// B=ceil(n/32) とすると、構築時間・領域は O(1+n+B log(B+1))。最初は全頂点が未マーク。
// set_marked(v,marked=true): マークの有無を設定。toggle(v): 反転して新しい状態を返す。各 O(log(n+1))。
// steiner_vertices(): マークした全頂点を結ぶ最小の部分木の頂点数。マークがなければ0。O(1)。
// steiner_vertices(v,root): rootを根としたvの部分木で、マークした頂点だけを対象にする。O(log(n+1))。
// marked(v)/size(): マークの有無と木全体の頂点数をそれぞれ O(1) で返す。
// コピー後のマークは独立。コピーは O(n+1)、ムーブ構築は O(1)。移動元は空。
// 同梱のLCA、HierarchicalBitset、FenwickTreeは各原本のAPI一覧を参照。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
