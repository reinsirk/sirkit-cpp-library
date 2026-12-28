# 重み付き Slope Trick

[WeightedSlopeTrick](../DataStructure/Weighted_Slope_Trick.cpp) は、整数座標で傾きが変わる凸な折れ線 $f$ を管理します。位置を動かせる範囲に制約があり、目標からの距離に応じて費用を払う動的計画法などに使えます。

```cpp
sirkit::WeightedSlopeTrick cost;
cost.add_abs(2, 3);
cost.add_abs(5);
assert(cost.min_value() == 3);
const auto original = cost.prepare_eval();
cost.shift(0, 4);
assert(cost.eval(6) == 3 && original.eval(6) == 13);
```

格納中の折点と重みの組の数を $K$ とします。同じ座標に複数の組がある場合は別々に数えます。

## 初期化とコピー

```text
WeightedSlopeTrick();
WeightedSlopeTrick(const WeightedSlopeTrick &other);
WeightedSlopeTrick(WeightedSlopeTrick &&other) noexcept;
WeightedSlopeTrick &operator=(WeightedSlopeTrick other) noexcept;
void swap(WeightedSlopeTrick &other) noexcept;
```

初期状態は $f(x)=0$ です。コピーは $O(K+1)$ 時間で、両者を独立に更新できます。ムーブすると、移動元は初期状態に戻ります。初期化、ムーブ、入れ替えは $O(1)$ 時間です。格納領域は $K$ の過去最大値に比例します。

更新で最小値、折点の座標、左右それぞれの移動量の累計、または座標からその累計を引いた値が `std::int64_t` の範囲を外れると、`std::overflow_error` を投げます。更新中に整数の範囲を超えたり、メモリの確保に失敗したりしても、元の関数は変わりません。

## `add_abs`・`add_left_hinge`・`add_right_hinge`

```text
void add_abs(std::int64_t x, std::uint64_t weight = 1);
void add_left_hinge(std::int64_t x, std::uint64_t weight = 1);
void add_right_hinge(std::int64_t x, std::uint64_t weight = 1);
```

`weight` を $w$ とすると、位置 $t$ で次の費用を加えます。$w=0$ なら何もしません。

- `add_abs` は $w\lvert t-x\rvert$ を加えます。
- `add_left_hinge` は $w\max(x-t,0)$ を加えます。
- `add_right_hinge` は $w\max(t-x,0)$ を加えます。

左右の間で重みを移す組の数を $C$ とすると、償却 $O((C+1)\log(K+2))$ 時間です。重みの一部だけを移す組も1個と数えます。

## `add_constant`

```text
void add_constant(std::int64_t value);
```

関数全体に `value` を加えます。$O(1)$ 時間です。

## `min_value`・`argmin`

```text
std::int64_t min_value() const noexcept;
WeightedSlopeTrick::Argmin argmin() const noexcept;
```

`min_value()` は最小値を、`argmin()` は最小値を取る閉区間を返します。いずれも $O(1)$ 時間です。`WeightedSlopeTrick::Argmin` のメンバー `lower` と `upper` は `std::optional<std::int64_t>` 型で、左端と右端を表します。その側に限りがなければ `std::nullopt` です。

## `shift`

```text
void shift(std::int64_t amount);
void shift(std::int64_t lower, std::int64_t upper);
```

`shift(a)` は $f(t-a)$ に、`shift(a, b)` は $\min_{t-b\le y\le t-a}f(y)$ に変えます。どちらも $O(1)$ 時間です。折点のない側には移動量を蓄積しません。

$a\le b$ が必要です。通常版では順序が逆なら `std::invalid_argument` を投げます。`SKIP_RUNTIME_CHECKS` を定義すると、この順序の検査だけを省きます。

## `clear_left`・`clear_right`

```text
void clear_left() noexcept;
void clear_right() noexcept;
```

`clear_left()` は $\min_{y\ge t}f(y)$ に、`clear_right()` は $\min_{y\le t}f(y)$ に変えます。消す側の移動量も0に戻します。消す組が $D$ 個なら $O(D+1)$ 時間です。

## `eval`

```text
std::int64_t eval(std::int64_t x) const;
```

$f(x)$ を返します。結果が `std::int64_t` に収まらなければ `std::overflow_error` を投げます。

$x$ における加算額が正の組を $A$ 個とすると、時間は $O(A+1)$、追加領域は $O(1)$ です。最小区間内では $O(1)$ 時間、最悪では $O(K+1)$ 時間です。

## `prepare_eval`・`WeightedSlopeTrick::Evaluator::eval`

```text
WeightedSlopeTrick::Evaluator prepare_eval() const;
std::int64_t WeightedSlopeTrick::Evaluator::eval(std::int64_t x) const;
Evaluator(const Evaluator &other);
Evaluator(Evaluator &&other) noexcept;
Evaluator &operator=(Evaluator other) noexcept;
```

同じ関数の値を多くの位置で調べるときは、`prepare_eval()` で照会用の索引を作れます。元の関数を更新したり破棄したりした後も、照会の対象は索引を作った時点の関数です。値が `std::int64_t` に収まらない位置を照会すると `std::overflow_error` を投げます。

照会回数が少ないときは、索引を作るよりも元の関数の `eval` で直接調べた方が早いことがあります。最小区間内での照会なら、元の `eval` は毎回 $O(1)$ 時間です。

この実装は64ビット整数を使うので、索引の作成とコピーには $O(K+1)$ の時間と領域がかかります。ここで $K$ は索引作成時の組の数です。ムーブには $O(1)$ 時間、1回の照会には $O(\log(K+2))$ 時間と $O(1)$ の追加領域がかかります。

[使用例](../Examples/weighted_slope_trick_example.cpp)・[Selling Cars の Verify](../Verify/current/submissions/weighted_slope_trick_selling_cars.cpp)・[Nyaan の参考実装](https://nyaannyaan.github.io/library/data-structure/slope-trick-weighted.hpp)

## 関連するライブラリ

整数列を非減少や非増加に直すときは、[単調回帰](isotonic_regression.md) の `isotonic_regression_l1` で絶対誤差の最小値と最適な列をまとめて求められます。二乗誤差に対しては同じファイルの `isotonic_regression` を使います。

[アルゴリズム解説](algorithms/weighted_slope_trick.md)
