# 最小和の部分集合畳み込み

仕事を二人で分けるときは、部分集合畳み込みで各集合 $S$ の最小費用を求めます。二人に任せる仕事は重ならず、片方が空でも構いません。全員が同じ料金表を使い、人数を自由に決められるときは、`min_sum_set_partition` で仕事全体の最小費用と分け方を求められます。

左に集合 $U$ を任せる費用を `f[U]`、右に集合 $V$ を任せる費用を `g[V]` とします。どちらも長さ $2^n$ の符号付き64ビット整数列で、$n$ は仕事の件数です。仕事 $i$ を含む集合では添字の下から $i$ ビット目を1にします。ビットは0始まりで、添字0は空集合を表します。

## `min_sum_subset_convolution`

```text
std::vector<std::int64_t> min_sum_subset_convolution(
    std::span<const std::int64_t> f, std::span<const std::int64_t> g)
```

長さ $2^n$ の表を返します。添字 $S$ の値は $U \subseteq S$ にわたる `f[U] + g[S ^ U]` の最小値です。負の費用も扱えます。時間は最悪 $O(3^n)$、領域は $O(2^n)$ です。片方の表の値がすべて等しいときは $O((n+1)2^n)$ 時間です。

## `min_sum_subset_convolution_with_argmin`

```text
MinSumSubsetResult min_sum_subset_convolution_with_argmin(
    std::span<const std::int64_t> f, std::span<const std::int64_t> g)
```

最小値の表 `values`（`std::vector<std::int64_t>`）と、左に任せる集合の表 `argmin`（`std::vector<std::size_t>`）を返します。同額なら `argmin[S]` は最小のビットマスクです。右に任せる集合は `S ^ argmin[S]` で求まります。

時間は最悪 $O(3^n)$、片方が定数なら $O((n+1)2^n)$ です。領域は $O(2^n)$ です。

## `min_sum_set_partition`

```text
MinSumSetPartitionResult min_sum_set_partition(
    std::span<const std::int64_t> cost)
```

長さ $2^n$ の表を渡します。`cost[S]` は集合 $S$ を1組にまとめたときの費用です。負の費用も使えます。`cost[0]` は無視します。

返り値の `cost` は全体の最小費用（`std::int64_t`）、`groups` は各組のビットマスクを並べた `std::vector<std::size_t>` です。各仕事はちょうど1組に入り、空の組はありません。組の順序は未指定です。最適な分け方が複数あれば、そのうち一つを返します。仕事が0件なら費用は0で、組の列は空です。最悪 $O(3^n)$ 時間、$O(2^n)$ 領域です。

## 共通の制約

- 表の長さは2のべきです。$n=0$ のときも1要素が必要です。畳み込みでは2つの表の長さをそろえます。長さが条件を満たさなければ `std::invalid_argument` を投げます。`SKIP_RUNTIME_CHECKS` を定義するとこの検査を省きます。
- 返す最小費用が `std::int64_t` に収まらなければ、検査の設定にかかわらず `std::overflow_error` を投げます。畳み込みでは各集合、分割では全体の答えが対象です。最小値にならない候補の和が上限を超えても構いません。`INT64_MAX` も通常の費用として扱います。
- 費用もマスクも厳密に比較します。内部で `double` を使うのは、比較する全候補を整数として正確に表せる場合だけです。
- 入力は変更しません。返り値は入力を破棄した後も使えます。

## 使用例

仕事が A、B の2件なら、空集合、A だけ、B だけ、両方の順に費用を並べます。

```cpp
const std::array<std::int64_t, 4> f{0, 2, 5, 7}, g{0, 2, 3, 8};
const auto cost = sirkit::min_sum_subset_convolution(f, g);
assert((cost == std::vector<std::int64_t>{0, 2, 3, 5}));
const auto plan = sirkit::min_sum_subset_convolution_with_argmin(f, g);
assert(plan.argmin[3] == 1); // A を左、B を右に任せて合計5。
assert(plan.argmin[1] == 0); // A だけなら同額。左は空集合。
```

二人の料金表が同じなら、左右に同じ表を渡せます。空集合の費用が0なら、もう一度同じ操作をすると、最大4人に分ける場合の最小費用が求まります。

```cpp
const auto two = sirkit::min_sum_subset_convolution(f, f);
const auto four = sirkit::min_sum_subset_convolution(two, two);
assert(two[3] == 7 && four[3] == 7);
```

次は A、B、C の仕事を分けます。A と B を一緒に任せる費用は3、C だけなら2です。マスク `0b011` と `0b100` の2組で合計5になります。

```cpp
const std::array<std::int64_t, 8> fee{0, 4, 4, 3, 2, 7, 7, 10};
const auto result = sirkit::min_sum_set_partition(fee);
assert(result.cost == 5 && result.groups.size() == 2);
```

[実装](../Math/Min_Sum_Subset_Convolution.cpp)・[使用例の全体](../Examples/min_sum_subset_convolution_example.cpp)・[AtCoder DP U の検証コード](../Verify/current/submissions/min_sum_subset_convolution_dp_u.cpp)

[アルゴリズム解説](algorithms/min_sum_subset_convolution.md)
