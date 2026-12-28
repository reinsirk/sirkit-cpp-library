# 範囲付き一次方程式の解の個数

$ax+by=t$ または $ax+by+cz=t$ を満たす整数の組を数えます。変数ごとに選べる範囲を指定できます。例えば $2x+3y=6$ で $0\le x<5$、$0\le y<3$ なら、解は $(0,2)$ と $(3,0)$ の 2 組です。

## `BoundedLinearVariable`

```text
struct BoundedLinearVariable {
    std::uint32_t coefficient, count;
};
```

`coefficient` はその変数に掛ける非負整数、`count` は選択肢の数です。変数の範囲は $0$ 以上 `count` 未満です。係数が $0$ でも変数の値が異なる組は別々に数えます。

## `count_bounded_linear_solutions`

```text
std::uint64_t count_bounded_linear_solutions(BoundedLinearVariable x, BoundedLinearVariable y,
                                             std::uint64_t target)
std::uint64_t count_bounded_linear_solutions(BoundedLinearVariable x, BoundedLinearVariable y,
                                             BoundedLinearVariable z, std::uint64_t target)
```

右辺を `target` としたときの解の個数を返します。どの変数も引数ごとに区別します。選択肢が $0$ 個の変数があれば答えは $0$ です。

答えが `std::uint64_t` に収まらない場合は `std::overflow_error` を送出します。この例外が起こり得るのは、3 変数で全ての係数と右辺が $0$ の場合だけです。

最大の係数を $A$ とすると、どちらも $O(\log(A+2))$ 時間、$O(1)$ 追加領域です。

## 使用例

```cpp
const sirkit::BoundedLinearVariable x{2, 5}, y{3, 3};
auto a = sirkit::count_bounded_linear_solutions(x, y, 6);         // 2
auto b = sirkit::count_bounded_linear_solutions(x, y, {1, 2}, 6); // 3
auto c = sirkit::count_bounded_linear_solutions(x, y, {0, 4}, 6); // 8
```

各変数を $1$ 以上 $N$ 以下から選ぶ場合は、全変数から $1$ ずつ引いて `count` に $N$ を指定します。右辺が係数の合計より小さければ解はありません。それ以外なら右辺から係数の合計を引いて渡します。

[実装](../Math/Bounded_Linear_Equation.cpp) ・ [使用例の全体](../Examples/bounded_linear_equation_example.cpp) ・ [Verify](../Verify/current/submissions/bounded_linear_equation.cpp)

[アルゴリズム解説](algorithms/bounded_linear_equation.md)
