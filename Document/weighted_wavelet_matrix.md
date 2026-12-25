# 重み付き Wavelet Matrix

[Weighted_Wavelet_Matrix.cpp](../DataStructure/Weighted_Wavelet_Matrix.cpp) は固定した列から、位置とキーが指定範囲に入る要素の個数と重み和を求めます。同じキーに別々の重みを付けても構いません。区間内で $k$ 番目に小さいキーや、重み和が初めて予算を超えるキーも調べられます。

- 位置は0始まりで、区間は半開区間 `[left,right)` です。`0 <= left <= right <= size()` を満たしてください。
- 以下では `sirkit::WeightedWaveletMatrix<Key, Sum>` を `Matrix` と略します。`Matrix::CountSum` は `std::pair<std::size_t, Sum>` で、個数と重み和の組です。集計の対象が空なら `{0, Sum{}}` です。
- `Sum` には `Sum{}` を零元とする可換加法群を使います。加減算が必要で、`bool` は使えません。組み込み整数の和は型のビット幅で剰余計算するため、実際の和が表現範囲に収まれば結果は厳密です。
- 列の長さを $n$、相異なるキーの数を $\sigma$、段数を $B=\lceil\log_2\sigma\rceil$ とします。空列では $B=0$ です。キーの比較、重みの加減算、値のコピーは定数時間とします。

## `WeightedWaveletMatrix`

```text
template <std::totally_ordered Key = std::int64_t, class Sum = std::int64_t>
    requires std::copyable<Key> && std::copyable<Sum> && std::default_initializable<Sum>
class WeightedWaveletMatrix;

WeightedWaveletMatrix() = default;
WeightedWaveletMatrix(std::span<const Key> keys, std::span<const Sum> weights);
```

既定では空です。列を渡すと同じ添字の `keys[i]` と `weights[i]` が対になります。構築後に元の列を変更したり破棄したりしても、照会結果は変わりません。

2列の長さが異なると `std::invalid_argument`、$n$ が `INT_MAX` を超えると `std::length_error` を送出します。

通常版で位置区間や `kth_smallest` の順位が範囲外なら `std::out_of_range` です。`SKIP_RUNTIME_CHECKS` を定義すると区間と順位の検査だけを省きます。

構築時間は64ビット以下の整数キーで $O(1+n(1+B))$、一般のキーで $O(1+n\log(n+1))$ です。格納領域は $O(1+n(1+B))$ で、構築中に追加で $O(1+n)$ 領域を使います。

## コピーとムーブ

```text
WeightedWaveletMatrix(const WeightedWaveletMatrix &) = default;
WeightedWaveletMatrix &operator=(const WeightedWaveletMatrix &other);
WeightedWaveletMatrix(WeightedWaveletMatrix &&other) noexcept;
WeightedWaveletMatrix &operator=(WeightedWaveletMatrix &&other) noexcept;
```

コピーは独立した行列を作ります。必要な時間と領域は $O(1+n(1+B))$ です。ムーブ構築は $O(1)$ で、移動元は空です。代入には置き換える行列を破棄する時間も必要です。自分自身への代入やコピー代入中の例外では、代入前の内容を保ちます。

## `size`

```text
std::size_t size() const noexcept;
```

要素数を返します。$O(1)$ 時間です。

## `empty`

```text
bool empty() const noexcept;
```

要素がなければ `true` を返します。$O(1)$ 時間です。

## `sum`

```text
Sum sum(std::size_t left, std::size_t right) const;
```

位置区間全体の重み和を返します。空区間の和は `Sum{}` です。$O(1)$ 時間です。

## `count_sum_less`

```text
Matrix::CountSum count_sum_less(std::size_t left, std::size_t right, const Key &upper) const;
```

位置区間内でキーが `upper` 未満の要素を集計します。`upper` にキー型の最大値を指定すると、最大値と等しいキーは集計から外れます。$O(1+B)$ 時間です。

## `count_sum_less_equal`

```text
Matrix::CountSum count_sum_less_equal(std::size_t left, std::size_t right, const Key &upper) const;
```

位置区間内でキーが `upper` 以下の要素を集計します。`upper` にキー型の最大値を指定すると、位置区間全体が対象です。$O(1+B)$ 時間です。

## `count_sum`

```text
Matrix::CountSum count_sum(std::size_t left, std::size_t right,
                           const Key &lower, const Key &upper) const;
```

位置区間内でキーが `[lower,upper)` に入る要素を集計します。`lower >= upper` なら `{0, Sum{}}` です。$O(1+B)$ 時間です。

## `count_sum_equal`

```text
Matrix::CountSum count_sum_equal(std::size_t left, std::size_t right, const Key &key) const;
```

位置区間内でキーが `key` に等しい要素を集計します。整数の最大値や文字列のように、次のキーを用意しにくい場合も指定できます。$O(1+B)$ 時間です。

## `kth_smallest`

```text
Key kth_smallest(std::size_t left, std::size_t right, std::size_t k) const;
```

位置区間内でキーを昇順に並べたとき、0始まりで `k` 番目のキーを返します。`0 <= k < right - left` が必要です。重みにかかわらず、同じキーも出現した回数だけ数えます。$O(1+B)$ 時間です。

`Key` が `bool` を除く64ビット以下の整数で、入力のキー列全体が昇順または降順なら、重複があっても構築は $O(1+n)$ 時間・領域、`kth_smallest` は $O(1)$ 時間です。

## `partition_prefix_by_key`

```text
struct Matrix::KeyPrefix {
    std::optional<Key> first_rejected;
    Matrix::CountSum accepted;
};

template <class Predicate>
    requires std::predicate<Predicate &, const Key &, const Matrix::CountSum &>
Matrix::KeyPrefix partition_prefix_by_key(std::size_t left, std::size_t right, Predicate pred) const;
```

構築時の相異なるキーを昇順に見て、`pred(key, 集計)` が初めて偽になる境界を探します。判定に渡すのは、位置区間内でキーが `key` 以下の要素の集計です。

- `first_rejected` は最初に偽になるキーで、`accepted` はそのキーより小さい要素の集計です。
- すべて真なら、境界は `std::nullopt`、集計は位置区間全体のものです。
- 位置区間に現れないキーも候補に含みます。行列自体が空なら判定を呼ばず、`{std::nullopt, {0, Sum{}}}` を返します。

判定は同じ引数に対して同じ結果を返し、キーを大きくしても偽から真に戻らないことが前提です。同じキーの要素はまとめて判定します。例えば、キーごとの重み和が非負で累積和が型に収まるときは、予算内かどうかを判定に使えます。

判定を呼ぶ順番は昇順とは限りません。呼び出しは高々 $B+1$ 回です。判定が定数時間なら、照会は $O(1+B)$ 時間、追加領域は $O(1)$ です。

## 使用例

```cpp
const std::vector<int> keys{3, 1, 3, -2};
const std::vector<std::int64_t> weights{8, 10, -4, 7};
const sirkit::WeightedWaveletMatrix<int> matrix(keys, weights);
const auto [count, total] = matrix.count_sum_less_equal(0, 4, 1); // 2, 17
const auto selected = matrix.kth_smallest(0, 4, 2);               // 3
const auto group = matrix.count_sum_equal(0, 4, selected);       // {2, 4}
const auto prefix = matrix.partition_prefix_by_key(0, 4, [](int, const auto &sum) {
    return sum.second <= 18;
});
// prefix.first_rejected == 3、prefix.accepted == {2, 17}
```

キー `3` の重み和は $8-4=4$ です。キーを小さい順にまとめて加えると累積和は $7,17,21$ となり、`3` で初めて18を超えます。

[通常の Wavelet Matrix](wavelet_matrix.md) は、値の取得や個数、順位の照会に使えます。

[使用例](../Examples/weighted_wavelet_matrix_example.cpp) ／ [重み和の Verify](../Verify/current/submissions/static_range_sum_with_upper_bound.cpp) ／ [境界探索の Verify](../Verify/current/submissions/weighted_wavelet_matrix_joiopen2025_b.cpp)

[アルゴリズム解説](algorithms/weighted_wavelet_matrix.md)
