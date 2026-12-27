# 単調回帰（PAVA）

観測値の順序を保ったまま、各値を少しずつ直して非減少列または非増加列にします。二乗誤差の和を最小にするなら `isotonic_regression`、絶対誤差の和を最小にするなら `isotonic_regression_l1` を使います。どちらも重みを指定できます。

```cpp
std::vector<int> a{3, 1, 4, 2};
auto fit = sirkit::isotonic_regression(a);
auto x = fit.fitted_values();                 // {2, 2, 3, 3}
auto y = sirkit::isotonic_regression_l1(a);   // y.values = {1, 1, 2, 2}, y.cost = 4
```

## 入力と順序

- `values` は長さ $n$ の列です。`weights` に同じ長さの正の重みを渡します。省略すると各要素の重みは1です。空列も渡せます。
- `std::vector`、`std::array`、配列など、`const` で長さを取得して先頭から繰り返し走査できる範囲を使えます。入力を変更せず、結果には入力への参照を残しません。
- 整数の要素型は全ての値が `std::int64_t` に収まるものに限ります。`std::uint32_t` は使えます。`std::uint64_t` の列は範囲を確かめてから符号付きの列に変換してください。
- `IsotonicOrder::nondecreasing` は隣り合う推定値を $x_i\le x_{i+1}$ に、`IsotonicOrder::nonincreasing` は $x_i\ge x_{i+1}$ にします。同じ値が連続しても構いません。

## `isotonic_regression`

```text
template<class R>
auto isotonic_regression(const R& values, IsotonicOrder order = IsotonicOrder::nondecreasing)
template<class R, class W>
auto isotonic_regression(const R& values, const W& weights,
                         IsotonicOrder order = IsotonicOrder::nondecreasing)
```

観測値 $a_i$ と重み $w_i$ に対し、指定した順序で $\sum_i w_i(x_i-a_i)^2$ が最小になる実数列を求めます。全ての値と重みが整数なら `IntegerPAVA`、浮動小数点数を含むなら `PAVA` を返します。どちらも結果に値を追加できます。時間・領域は $O(n+1)$ です。

```cpp
std::vector<int> values{3, 1}, weights{3, 1};
auto fit = sirkit::isotonic_regression(values, weights);
auto x = fit.fitted_values();  // どちらも (3*3 + 1*1) / 4 = 2.5
```

## `IntegerPAVA` と `PAVA`

```text
explicit IntegerPAVA(IsotonicOrder order = IsotonicOrder::nondecreasing)
explicit PAVA(IsotonicOrder order = IsotonicOrder::nondecreasing)
```

空列から始めます。`IntegerPAVA` は平均を丸めずに比較します。`PAVA` は有限の値と重みを `long double` で扱い、計算した平均を許容誤差なしで比較します。桁落ちや丸めの影響で、推定値やブロックの境界が厳密な計算と異なる場合があります。

初期化は $O(1)$ 時間です。使用する領域は確保したブロック数に比例します。コピーは独立し、ムーブした元は空になります。

## `push`

```text
void IntegerPAVA::push(std::int64_t value, std::int64_t weight = 1)
void PAVA::push(long double value, long double weight = 1)
```

末尾に観測値と正の重みを追加し、先頭からここまでの推定値を更新します。前の推定値も変わり得ます。整数版には整数だけを渡します。1回あたり償却 $O(1)$ 時間です。現在のブロック数を $b$ とすると、1回の追加で最大 $b$ 個をまとめるため、最悪 $O(b+1)$ 時間です。

```cpp
sirkit::IntegerPAVA p;
p.push(3);
p.push(1);
auto m = p.blocks().back().mean();  // 2
p.push(4);
auto last = p.blocks().back().mean();  // 4
```

## `blocks`

```text
std::span<const IntegerPAVA::Block> IntegerPAVA::blocks() const & noexcept
std::span<const PAVA::Block> PAVA::blocks() const & noexcept
std::vector<IntegerPAVA::Block> IntegerPAVA::blocks() && noexcept
std::vector<PAVA::Block> PAVA::blocks() && noexcept
```

同じ推定値が続く極大区間を先頭から順に返します。各ブロックの `first` と `last` は0始まりの半開区間 `[first,last)`、`weight` はその区間の重みの合計です。`IntegerPAVA::Block` は `IntegerIsotonicBlock`、`PAVA::Block` は `IsotonicBlock` の別名です。

名前のある変数からは読み取り専用の `span` を返します。更新・移動・破棄の前に使い切ってください。一時オブジェクトや `std::move(p)` からはブロック列の所有権を移して `vector` を返します。`const` の右辺値からは呼べません。いずれも $O(1)$ 時間です。

## `mean`

```text
long double IntegerIsotonicBlock::mean() const noexcept
long double IsotonicBlock::mean() const noexcept
```

ブロックの重み付き平均を $O(1)$ 時間で返します。整数版でも返すときに丸めが入ることがあります。内部で保存する `value` の意味は表現によって変わるため、推定値は `mean()` で読み取ってください。

## `quotient_remainder`

```text
std::pair<std::int64_t, std::int64_t> IntegerIsotonicBlock::quotient_remainder() const noexcept
```

整数版の平均を $q+r/\mathrm{weight}$ と表したときの整数の組 $(q,r)$ を $O(1)$ 時間で返します。$q$ は床で $0\le r<\mathrm{weight}$ です。例えば重みがともに1の `{0,-1}` を非減少にしたブロックでは、平均が $-1/2$、戻り値が `{-1,1}` です。

## `fitted_values`

```text
std::vector<long double> IntegerPAVA::fitted_values() const
std::vector<long double> PAVA::fitted_values() const
```

推定値を入力と同じ長さの列に展開します。返した列は以降の更新の影響を受けません。時間・追加領域は $O(n+1)$ です。

## `size` と `empty`

```text
std::size_t IntegerPAVA::size() const noexcept
std::size_t PAVA::size() const noexcept
bool IntegerPAVA::empty() const noexcept
bool PAVA::empty() const noexcept
```

`size()` は観測値の個数、`empty()` は観測値がないかを返します。ブロック数は `blocks().size()` で取得できます。いずれも $O(1)$ 時間です。

## `reserve` と `clear`

```text
void IntegerPAVA::reserve(std::size_t n)
void PAVA::reserve(std::size_t n)
void IntegerPAVA::clear() noexcept
void PAVA::clear() noexcept
```

`reserve(n)` は $n$ ブロックを格納できる領域を予約します。`clear()` は順序の指定と確保した領域を保ち、空列に戻します。どちらも既存のブロック数を $b$ として最悪 $O(b+1)$ 時間です。

## `isotonic_regression_l1`

```text
template<class R>
IsotonicL1Result isotonic_regression_l1(const R& values,
                                       IsotonicOrder order = IsotonicOrder::nondecreasing)
template<class R, class W>
IsotonicL1Result isotonic_regression_l1(const R& values, const W& weights,
                                       IsotonicOrder order = IsotonicOrder::nondecreasing)
```

整数の観測値と重みを渡します。`IsotonicL1Result::cost` は $\sum_i w_i|x_i-a_i|$ の最小値（`std::uint64_t`）、`values` は最適な整数列（`std::vector<std::int64_t>`）です。最適解が複数ある場合、非減少なら各位置で最小、非増加なら各位置で最大の解を選びます。空列では費用0と空列を返します。

折れ線の傾きの変化をヒープで管理します。時間は $O((n+1)\log(n+2))$、領域は $O(n+1)$ です。重みの合計に上限を設けていません。

```cpp
std::vector<int> values{1, 4}, weights{1, 3};
auto fit = sirkit::isotonic_regression_l1(
    values, weights, sirkit::IsotonicOrder::nonincreasing);
// fit.cost = 3, fit.values = {4, 4}
```

## 例外

- 長さの不一致、重みが正でない場合、実数版で値や重みが有限でない場合は `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` で検査を省く場合も同じ前提を守ってください。
- 二乗誤差版では、計算途中を含めて一つのブロックの重みの合計が型に収まらなければ `std::overflow_error` を送出します。`push` が失敗したときは追加前の状態を保ちます。観測値の個数が `std::size_t` を超えると `std::length_error` です。
- 絶対誤差版は最小費用が `std::uint64_t` を超えた場合に `std::overflow_error` を送出します。重みや費用のオーバーフローは検査省略時も検出します。

## 使い分けと応用

- 各位置から始まる区間の平均の最大値を求めるには、右から順に `push` し、その直後に `blocks().back().mean()` を読みます。[ABC341 G](https://atcoder.jp/contests/abc341/tasks/abc341_g) の解法です。
- 整数列を狭義増加に直す最小の絶対誤差は、各値から添字を引いて非減少の問題に変換すると求まります。復元した列には添字を足し戻します。[AWC0100 N](https://atcoder.jp/contests/awc0100/tasks/awc0100_n) で使っています。
- 1か所に複数の観測値があるときは、[組ごとの絶対誤差を最小にする単調回帰](grouped_isotonic_regression.md)を使えます。
- 前の値から動かせる範囲の指定や、別の費用関数との合成には [Slope Trick](slope_trick.md) と [重み付き Slope Trick](weighted_slope_trick.md) が使えます。

[実装](../Algorithm/Isotonic_Regression.cpp) ・ [使用例全体](../Examples/isotonic_regression_example.cpp)

[アルゴリズム解説](algorithms/isotonic_regression.md)
