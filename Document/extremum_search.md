# 有限列・周期列・実数区間の極値探索

添字または座標を受け取って値を返す関数 `f` を渡します。同じ入力には同じ値を返してください。既定の比較は小さいほうを優先します。最後の引数に `std::greater<>{}` を渡すと、極小と極大が入れ替わります。

**極小点**は隣のどの値よりも大きくない位置です。例えば `{5,5,5,1}` では先頭も極小点です。**最小点**が欲しいときは、最小値の区間まで狭義に減少し、その後は狭義に増加する単峰列に使います。最小値をとる位置は複数連続しても構いません。単調列も含みます。

## 有限列から添字を1つ求める

`n` は正の `std::int64_t` で、`f(i)` に渡す添字と戻り値は [0,n) の `std::int64_t` です。端点では存在する隣だけを比較します。いずれも評価回数は O(log(n+1))、補助領域は O(1) です。

| 呼び出し | 選ぶ目安 |
| --- | --- |
| `binary_local_minimum(n, f, less = {})` | 比較が重い場合。隣り合う値の比較は最大 ⌈log₂ n⌉ 回、評価はその2倍です。 |
| `interval_halving_local_minimum(n, f, less = {})` | 両端より悪くない内点を残し、左右の区間を半分にします。 |
| `fibonacci_local_minimum(n, f, less = {})` | シミュレーションなどで評価が重い場合。同じ添字を2度評価しません。 |
| `ternary_unimodal_minimum(n, f, less = {})` | **単峰列専用**の三分探索。残り3点以下は二分探索で決めます。 |

```cpp
const std::array a{7, 3, 1, 4, 9};
auto f = [&](std::int64_t i) { return a[i]; };
auto i = sirkit::binary_local_minimum(5, f);           // 2
auto j = sirkit::interval_halving_local_minimum(5, f); // 2
auto k = sirkit::fibonacci_local_minimum(5, f);        // 2
auto t = sirkit::ternary_unimodal_minimum(5, f);       // 2
```

一般の列で三分探索を使うと、極小点すら残らないことがあります。例えば `{10, 6, 1, 2, 4, 5, 11, 8, 0, 7, 3, 9}` で比較する添字は順に (3,8)、(5,9)、(5,7) です。閉区間は [0,11] → [3,11] → [3,9] → [3,7] と縮み、極小点の添字2、8、10がすべて外れます。

## 周期列の極値を求める

先頭と末尾も隣り合います。有限列と同じ型で1周期分の長さと関数を渡します。単峰性は不要です。各関数の評価回数は O(log(n+1))、補助領域は O(1) です。

| 呼び出し | 戻り値と特徴 |
| --- | --- |
| `cyclic_binary_local_minimum(n, f, less = {})` | 極小点の添字。傾きが切り替わる範囲を決め、極小点の側だけを二分探索します。 |
| `cyclic_interval_halving_local_minimum(n, f, less = {})` | 極小点の添字。評価は最大 1 + 2⌈log₂ n⌉ 回です。 |
| `cyclic_fibonacci_local_minimum(n, f, less = {})` | 極小点の添字。評価が重い場合に向きます。 |
| `cyclic_local_extrema(n, f, less = {})` | 極小点と極大点の添字をこの順に組で返します。比較は合計で最大 2⌈log₂ n⌉ 回です。 |

```cpp
// 上の f を使う。添字4の両隣は3と0。
auto [lo, hi] = sirkit::cyclic_local_extrema(5, f); // 2, 4
auto p = sirkit::cyclic_binary_local_minimum(5, f); // 2
auto q = sirkit::cyclic_interval_halving_local_minimum(5, f); // 2
auto r = sirkit::cyclic_fibonacci_local_minimum(5, f, std::greater<>{}); // 4
```

同値があると極小点と極大点が同じ位置になる場合があります。候補が複数あればどれを返すかは未規定です。評価回数を重視して両方欲しい場合は、周期列のフィボナッチ探索を通常順と逆順で1回ずつ呼べます。

## 実数区間で最小点を挟む

- `golden_section_search(l, r, f, iterations = 80, less = {})` は黄金分割探索です。評価は最大で反復回数に1を加えた回数です。
- `ternary_search(l, r, f, iterations = 80, less = {})` は三分探索です。評価は最大で反復回数の2倍です。

有限な同じ浮動小数点型の両端 l ≤ r と、閉区間上の単峰関数を渡します。戻り値は絞り込んだ区間の両端です。近似点にはその中点を使えます。補助領域は O(1) です。

```cpp
auto cost = [](double x) { return x * x; };
auto [l, r] = sirkit::golden_section_search(-1.0, 3.0, cost);
double x = std::midpoint(l, r); // <numeric> を使用。0 に近い値
auto [a, b] = sirkit::ternary_search(-1.0, 3.0, cost, 100);
```

反復回数は非負です。0回なら元の区間を返します。丸めで内部の点を区別できなくなると終了します。関数値の丸めで比較を誤ると、真の最小点が区間から外れる可能性があります。

検査有効時は長さ、区間、反復回数の前提に違反すると `std::invalid_argument` を送出します。単峰性は検査しません。

[実行例](../Examples/extremum_search_example.cpp) · [整数探索の Verify（ABC279 D）](https://atcoder.jp/contests/abc279/tasks/abc279_d) · [アルゴリズム解説](algorithms/extremum_search.md)
