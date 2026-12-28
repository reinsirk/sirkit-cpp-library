# 区間代入・切り捨て除算・区間和

[RangeAssignDivideSum](../DataStructure/Range_Assign_Divide_Sum.cpp) は、非負整数の列のうち、指定した区間の値を一括で置き換えたり、各値を同じ整数で割ったりできます。更新の合間に、任意の区間の和を取得できます。

例えば、4支店の在庫を支店ごとに3個ずつ箱に詰めるとします。余りは支店をまたいで合わせないので、できる箱の数は $2+1+2+1=6$ です。全店の在庫 $23$ 個をまとめて3で割った商 $7$ とは異なります。

```cpp
const std::vector<std::int64_t> stock{8, 5, 6, 4};
sirkit::RangeAssignDivideSum boxes(stock);
boxes.divide(0, boxes.size(), 3);         // {2, 1, 2, 1}
const auto total = boxes.sum(0, 4);       // 6
boxes.assign(1, 3, 5);                    // {2, 5, 5, 1}
const auto first_three = boxes.sum(0, 3); // 12
```

## 構築

```text
RangeAssignDivideSum();
explicit RangeAssignDivideSum(std::size_t n, std::int64_t x = 0);
explicit RangeAssignDivideSum(std::span<const std::int64_t> a);
```

順に、空の列、値 `x` を $n$ 個並べた列、配列 `a` をコピーした列を作ります。初期値はすべて非負です。`std::vector<std::int64_t>` はそのまま渡せます。`std::span` は要素型の異なる配列を自動変換しないので、配列の要素型を `std::int64_t` にそろえてください。

列の長さを $n$ とすると、構築には $O(n+1)$ 時間・領域が必要です。更新によって列の長さは変わりません。

## 区間の更新

```text
void assign(std::size_t l, std::size_t r, std::int64_t x);
void divide(std::size_t l, std::size_t r, std::int64_t d);
```

区間はすべて0始まりの半開区間 $[l,r)$ で、$0\le l\le r\le n$ が必要です。

- `assign` は区間の各値を非負整数 `x` に置き換えます。$O(\log(n+2))$ 時間です。
- `divide` は区間の各値 $a_i$ を $\lfloor a_i/d\rfloor$ に置き換えます。除数 `d` は正整数です。1回の更新には最悪 $O(n+1)$ 時間かかります。

空区間の更新と1による除算は列を変えません。空区間でも値と除数の条件は同じです。

初期値と代入値の最大を $U$ とします。値がないときは $U=0$ とします。構築と、その後の `assign` と `divide` を合わせた $q$ 回の更新にかかる合計時間は $O((n+1+q\log(n+2))\log(U+2))$ です。

## 和と各要素の取得

```text
std::int64_t sum(std::size_t l, std::size_t r) const;
std::int64_t get(std::size_t i) const;
std::vector<std::int64_t> values() const;
std::size_t size() const noexcept;
bool empty() const noexcept;
```

| 操作 | 戻り値 | 時間 |
| --- | --- | --- |
| `sum(l, r)` | $[l,r)$ の和。空区間なら0 | $O(\log(n+2))$ |
| `get(i)` | $0\le i<n$ にある要素 $a_i$ | $O(\log(n+2))$ |
| `values()` | 列全体のコピー | $O(n+1)$ |
| `size()` | 列の長さ | $O(1)$ |
| `empty()` | 列が空なら `true` | $O(1)$ |

`sum` は、指定した区間の和が `std::int64_t` の最大値 $M$ を超えたときに `std::overflow_error` を送出します。

例えば、列 $[M,M]$ で `sum(0, 2)` を呼ぶと例外になります。このときも `get(0)` と `sum(1, 2)` の戻り値は $M$ です。`divide(0, 2, 2)` を行うと、`sum(0, 2)` は $M-1$ を返します。

## コピーと移動

```text
RangeAssignDivideSum(const RangeAssignDivideSum &);
RangeAssignDivideSum(RangeAssignDivideSum &&other) noexcept;
RangeAssignDivideSum &operator=(RangeAssignDivideSum other) noexcept;
```

コピーは $O(n+1)$ 時間・領域で、コピー後の更新は元の列に影響しません。更新の合計時間を見積もる際には、コピーをその時点の値からの新たな構築として数えてください。

移動構築には $O(1)$ 時間かかり、別のオブジェクトに移動した後の移動元は空列です。代入には代入先の古い内容を破棄する時間もかかります。

## 入力検査と例外

不正な区間や添字には `std::out_of_range`、負の初期値・代入値や0以下の除数には `std::invalid_argument` を送出します。配列の長さが格納できる上限を超えると `std::length_error` を送出します。更新が入力検査で失敗しても列は変わりません。

`SKIP_RUNTIME_CHECKS` を定義すると、区間と添字の範囲、初期値と代入値の非負性を呼び出し側で保証する必要があります。除数、配列の長さ、和の上限は常に検査します。

[使用例](../Examples/range_assign_divide_sum_example.cpp) ／ [Verify](../Verify/current/submissions/range_assign_divide_sum.cpp) ／ [区間の上限・下限変更と加算](segment_tree_beats.md)

[アルゴリズム解説](algorithms/range_assign_divide_sum.md)
