# 素数法を固定した離散対数

同じ素数法と原始根で離散対数を繰り返し求めます。前計算した対数または累乗を、すべての問い合わせで使います。

## 構築

```text
PrimeDiscreteLogarithm(std::uint32_t prime, std::uint32_t generator,
                       std::uint64_t expected_queries = 1)
```

素数 `prime` とその原始根 `generator` を指定します。`expected_queries` は問い合わせ回数の目安です。問い合わせ回数に上限はありません。

通常は Baby-step Giant-step を使います。前計算する累乗の個数を $B$ とすると、構築は期待 $O(B+\sqrt{\mathrm{prime}})$ 時間、保持領域は $O(B)$ です。`expected_queries` が大きいほど $B$ を増やします。

`prime >= 2^22` かつ `expected_queries >= 256` では、$\lfloor\sqrt{\mathrm{prime}}\rfloor$ 以下の正整数の対数を前計算します。構築は期待 $O(\mathrm{prime})$ 時間、領域は構築中と構築後のいずれも $O(\sqrt{\mathrm{prime}})$ です。

法が $2^{22}$ 以上 $2^{30}$ 以下で `expected_queries >= 200000` の場合は、分数の表と奇数の対数表も使います。奇数の表の要素数を $M$ とすると、追加の構築時間と領域は $O(M)$ です。法に依存しない分数の表は、最初に必要になった時点で作ります。

## `log`

```text
std::uint32_t log(std::uint32_t value) const
```

$\mathrm{generator}^x\equiv \mathrm{value}\pmod{\mathrm{prime}}$ を満たす最小の非負整数 $x$ を返します。`value` は 1 以上 `prime` 未満です。累乗を前計算する方式では期待 $O(\mathrm{prime}/B+1)$ 時間、小さい整数の対数と互除法を使う方式では $O(\log\mathrm{prime})$ 時間です。分数と奇数の表を使う方式は $O(1)$ 時間です。

```cpp
const sirkit::PrimeDiscreteLogarithm table(7, 3, 2);
const auto exponent = table.log(2); // 3^2 = 2 mod 7
```

## `log_batch`

```text
void log_batch(std::span<std::uint32_t> values) const
```

列の各要素を、その値の離散対数で上書きします。入力範囲と1件あたりの計算量は `log` と同じです。空の列も渡せます。検査有効時に範囲外の要素があれば、上書き前に `std::out_of_range` を投げます。分数と奇数の表があり、実行環境がAVX2を使える場合は、8件ずつ処理します。

[使用例](../Examples/prime_discrete_logarithm_example.cpp) ／ [Verify](../Verify/current/submissions/discrete_logarithm_fixed_mod.cpp)

[アルゴリズム解説](algorithms/discrete_logarithm.md)
