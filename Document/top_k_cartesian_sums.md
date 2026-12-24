# 直積と部分集合の和の上位 K 個

買い物で各売り場から必ず1品選ぶなら `top_k_cartesian_sums`、品物ごとに買うかを決めるなら `top_k_subset_sums` を使います。どちらの戻り値も、合計金額を指定した順で並べた列です。同じ値でも選んだ添字が違えば別々に数えます。

## `top_k_cartesian_sums(groups, k, order)`

各組からちょうど1個ずつ選びます。`groups` には組ごとに `std::vector<std::int64_t>` を用意し、それらを並べて渡します。組の長さはばらばらでもよく、並べ替えも不要です。

```cpp
const std::vector<std::vector<std::int64_t>> groups{{1, 4}, {2, 5}};
const auto sums = sirkit::top_k_cartesian_sums(groups, 3); // {9, 6, 6}
```

和が6になる選び方は $1+5$ と $4+2$ の2通りです。空の組が1つでもあると選び方がなく、空列を返します。組が0個なら空の選び方が1通りあり、和は0です。

## `top_k_subset_sums(values, k, order)`

`values` には `std::int64_t` の配列や `std::vector` を渡します。負数と0も使えます。各添字を選べるのは1回までです。空集合も和が0の1通りとして数えます。

```cpp
const std::vector<std::int64_t> values{-4, 0, 7};
const auto high = sirkit::top_k_subset_sums(values, 5); // {7, 7, 3, 3, 0}
const auto low = sirkit::top_k_subset_sums(values, 3, sirkit::CartesianSumOrder::smallest);
// low は {-4, -4, 0}
```

例えば7だけ選んでも、7と0を選んでも和は7です。`values` が空なら空集合だけが残ります。

## 共通の引数と戻り値

- `k` は取り出す個数の上限で、型は `std::size_t` です。0なら常に空列です。選び方が `k` 通り未満なら全部返します。
- `order` は `sirkit::CartesianSumOrder::largest` で大きい順（既定）、`sirkit::CartesianSumOrder::smallest` で小さい順です。
- 戻り値は `std::vector<std::int64_t>` です。入力は変更しません。返す範囲の和が1つでも `std::int64_t` に収まらなければ `std::overflow_error` を送出します。途中の和や出力の範囲外の和は、この制約を受けません。

入力の総要素数を $S$、実際に返す個数を $r$ とします。64ビット整数の演算を定数時間とすると、どちらも最悪 $O(S+r+1)$ 時間、$O(r+1)$ 追加領域です。

[使用例](../Examples/top_k_cartesian_sums_example.cpp) ／ [直積の Verify](../Verify/current/submissions/top_k_cartesian_sums_abc123_d.cpp)

[アルゴリズム解説](algorithms/top_k_cartesian_sums.md)
