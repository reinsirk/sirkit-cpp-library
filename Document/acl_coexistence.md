# AtCoder Library と一緒に使う

Sirkit と AtCoder Library (ACL) は、同じ C++ ファイルに読み込めます。たとえば次の例では、両方の名前空間を取り込み、ACL の `fenwick_tree` と Sirkit の `FenwickTree` を使います。

```cpp
#include <atcoder/fenwicktree>
#include "DataStructure/Fenwick_Tree.cpp"

using namespace atcoder;
using namespace sirkit;

int main()
{
    fenwick_tree<int> acl(3);
    FenwickTree<int> sirkit_tree(3);
    acl.add(1, 7);
    sirkit_tree.add(1, 7);
    return acl.sum(0, 3) == sirkit_tree.sum(0, 3) ? 0 : 1;
}
```

## modint の型を選ぶ

[Sirkit の ModInt](modint.md) でも `val()`、`pow(n)`、`inv()` などを ACL と同じように呼べます。両方の型を使う場合、同じ法でも型は別です。値を渡すときは `sirkit::ModInt998244353 x = acl_value.val();` のように余りを取り出します。

| ACL | Sirkit |
| --- | --- |
| `atcoder::static_modint<m>` | `sirkit::StaticModInt<m>` |
| `atcoder::modint998244353` | `sirkit::ModInt998244353` |
| `atcoder::modint1000000007` | `sirkit::ModInt1000000007` |
| `atcoder::dynamic_modint<id>` | `sirkit::DynamicModInt<id>` |
| `atcoder::modint` | `sirkit::ModInt` |

動的な法は両ライブラリで別々に管理します。両方で同じ法を使う場合は、それぞれの型で `set_mod(m)` を呼びます。

## 以前の Sirkit から更新する

以前のコードでは、表の左欄と同じ名前が Sirkit にもありました。Sirkit を呼び出している箇所で、その名前を右欄に置き換えます。左欄の名前は ACL のコードで引き続き使えます。Sirkit の引数、戻り値、メンバー関数の呼び出し方は従来どおりです。

| ACL | Sirkit |
| --- | --- |
| `atcoder::fenwick_tree` | [`sirkit::FenwickTree`](fenwick_tree.md) |
| `atcoder::segtree` | [`sirkit::SegmentTree`](segment_tree.md) |
| `atcoder::lazy_segtree` | [`sirkit::LazySegmentTree`](lazy_segment_tree.md) |
| `atcoder::mf_graph` | [`sirkit::MaxFlowGraph`](max_flow.md) |
| `atcoder::scc_graph` | [`sirkit::SccGraph`](scc.md) |
| `atcoder::two_sat` | [`sirkit::TwoSat`](two_sat.md) |
| `atcoder::floor_sum` | [`sirkit::sum_floor_linear`](floor_sum.md) |
| `atcoder::suffix_array` | [`sirkit::build_suffix_array`](suffix_array.md) |
| `atcoder::lcp_array` | [`sirkit::build_lcp_array`](suffix_array.md) |
| `atcoder::z_algorithm` | [`sirkit::build_z_array`](z_algorithm.md) |

[AtCoder Library のリファレンス](https://atcoder.github.io/ac-library/production/document_ja/)
