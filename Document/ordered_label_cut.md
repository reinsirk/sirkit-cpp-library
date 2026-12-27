# 多値の燃やす埋める問題

[OrderedLabelCut](../Graph/Ordered_Label_Cut.cpp) は変数ごとに整数のラベルを1つ選び、費用の合計を最小にします。1変数の費用は自由に設定できます。2変数の費用に使えるのは、差の絶対値や二乗などの Monge 条件を満たす関数です。

次の例では隣り合う2か所のうち、左の高さを2に固定します。費用は右の高さの2倍と段差の二乗の合計です。右の高さが2以上なら報酬5を受け取れます。

```cpp
sirkit::OrderedLabelCut cut({4, 4, 2});
cut.fix(0, 2);
cut.add_unary(1, [](int y) { return 2 * y; });
cut.add_pairwise(0, 1, [](int x, int y) { return (x - y) * (x - y); });
cut.add_unary(2, [](int z) { return -5 * z; });
cut.add_implication(2, 1, 1, 2); // 報酬を受け取るなら右の高さは2以上
const auto [cost, labels] = cut.solve(); // -1, {2, 2, 1}
```

## `OrderedLabelCut`

```text
explicit OrderedLabelCut(const std::vector<int> &counts);
```

変数 $i$ のラベル $x_i$ は $0$ 以上 $k_i=\mathrm{counts}[i]$ 未満です。変数番号は $0$ から $n-1$ までで、$n$ は `counts.size()` です。変数が0個でも構築できます。

すべての $k_i$ は正で、しきい値の総数 $T=\sum_i(k_i-1)$ は `INT_MAX-2` 以下にします。違反すると `std::length_error` を送出します。構築は $O(n+1)$ 時間・領域です。引数の配列への参照は保持しません。

## `add_unary`

```text
template <class Cost>
void add_unary(std::size_t i, Cost cost);
```

費用 $\mathrm{cost}(x_i)$ を加えます。負の値を指定すると、その分の利得を表せます。費用の計算を1回 $O(1)$ として償却 $O(k_i)$ 時間です。

この操作と `add_pairwise` の `cost` はラベルを `int` で受け取り、64ビット以下の符号付き整数を返す関数です。同じ引数には同じ値を返し、計算中にモデルを変更しないでください。関数は追加時だけ呼び出します。追加に失敗しても、それまでの費用と制約は変わりません。

## `add_pairwise`

```text
template <class Cost>
void add_pairwise(std::size_t i, std::size_t j, Cost cost);
```

費用 $F(x_i,x_j)=\mathrm{cost}(x_i,x_j)$ を加えます。対称性は不要です。例えば表から費用を読むには `[&](int a, int b) { return table[a][b]; }` を渡します。

$i\ne j$ のときは $1\le a<k_i,\ 1\le b<k_j$ のすべての組で次の Monge 条件が必要です。違反すると `std::invalid_argument` を送出します。

$$
F(a-1,b-1)+F(a,b)\le F(a,b-1)+F(a-1,b).
$$

費用の計算を1回 $O(1)$ として償却 $O(k_i k_j)$ 時間です。$i=j$ なら対角成分 $F(a,a)$ だけを使うため、Monge 条件は不要で、償却 $O(k_i)$ 時間で追加できます。

## `add_absolute_difference`

```text
void add_absolute_difference(std::size_t i, std::size_t j, std::int64_t weight = 1);
```

費用 $\mathrm{weight}\cdot |x_i-x_j|$ を加えます。2変数のラベル数は異なっていても構いません。負の重みには `std::invalid_argument` を送出します。償却 $O(k_i+k_j)$ 時間で、重みが0のときや $i=j$ のときは $O(1)$ 時間です。

## `fix`

```text
void fix(std::size_t i, int label);
```

$x_i$ を `label` に固定します。$0\le \mathrm{label}<k_i$ が必要です。何度でも同じ値を指定できます。固定済みの変数に別の値を指定すると `std::domain_error` を送出します。$O(1)$ 時間です。

## `add_implication`

```text
void add_implication(std::size_t i, int a, std::size_t j, int b);
```

$x_i\ge a$ なら $x_j\ge b$ という制約を加えます。$1\le a<k_i,\ 1\le b<k_j$ が必要です。$i=j$ でも使えます。償却 $O(1)$ 時間です。

## `solve`

```text
struct OrderedLabelCutResult {
    std::int64_t cost;
    std::vector<int> labels;
};
OrderedLabelCutResult solve() const;
```

`cost` に最小費用、`labels[i]` に $x_i$ の値を返します。最適解が複数あれば、すべての変数で同時に最小のラベルを選びます。変数がなければ費用は0で、ラベル列は空です。制約を満たす割り当てがなければ `std::domain_error` を送出します。

費用や制約を追加した後も呼び出せます。記録した差分・定数・含意の総数を $M$ とすると、1回あたり $O(n+(T+2)^2(T+M+1))$ 時間、$O(n+T+M+1)$ 領域です。固定した変数の値を代入して各変数の費用だけが残れば、$O(n+T+M+1)$ 時間で解けます。

## コピーと移動

```text
OrderedLabelCut(const OrderedLabelCut &);
OrderedLabelCut(OrderedLabelCut &&other) noexcept;
OrderedLabelCut &operator=(OrderedLabelCut other) noexcept;
```

コピーは独立で $O(n+M+1)$ 時間・領域です。移動構築は $O(1)$ 時間で、移動元は変数0個の状態になります。代入には元の内容を破棄する費用もかかります。

## 数値の範囲と入力検査

各費用を分解するときの隣接差とその差分、最終的な最小費用は `std::int64_t` に収めてください。最小カットに使う有限辺の容量の合計は `UINT64_MAX` 未満です。範囲を超えると `std::overflow_error` を送出します。`cost` の内部では呼び出し側で演算の範囲を確認してください。

中間の和は128ビットで計算します。拡張整数を使えない環境や `SIRKIT_FORCE_STANDARD_ARITHMETIC` を定義した場合は64ビット整数2個で表します。

変数番号、ラベル、しきい値が範囲外なら `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` で省けるのはこれらの範囲と Monge 条件、負の重みの検査です。算術の範囲と制約の矛盾は引き続き検査します。

[使用例](../Examples/ordered_label_cut_example.cpp) ／ [ラベル復元の Verify](../Verify/current/submissions/ordered_label_cut.cpp) ／ [含意制約の Verify](../Verify/current/submissions/ordered_label_cut_threshold.cpp) ／ [同梱の二値最適化](project_selection.md)

[アルゴリズム解説](algorithms/ordered_label_cut.md)
