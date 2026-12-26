# 固定法・動的法の剰余整数（ModInt）

[ModInt](../Math/ModInt.cpp) は計算のたびに法 `m` で割った余りを保持します。法が決まっているときは `sirkit::StaticModInt<m>`、入力で決まるときは `sirkit::ModInt` を使います。[ACL と併用する場合の型名](acl_coexistence.md#modint-の型を選ぶ)

## API

以下では使う型を `Mint`、整数型（`std::integral`）を `Integer` と書きます。`V` は通常 `int` です。固定法で `m > INT_MAX` のときは `std::uint32_t` です。

例外の説明は通常版の検査を有効にした場合のものです。`SKIP_RUNTIME_CHECKS` を定義すると実行時の検査を省くため、呼び出し側で制約を守ってください。

### 型と別名

```text
sirkit::StaticModInt<std::uint32_t M>
sirkit::DynamicModInt<int Id = -1>
using ModInt998244353 = StaticModInt<998244353>;
using ModInt1000000007 = StaticModInt<1000000007>;
using ModInt = DynamicModInt<>;
```

固定法では `M` が法です。動的法では `Id` ごとに法を設定します。複数の法を同時に使うときは `DynamicModInt<0>` と `DynamicModInt<1>` のように型を分けます。

**制約:** `M >= 1`。異なる型の値を直接演算することはできません。

**計算量:** 1個あたりの領域は O(1) です。

### mod・set_mod

```text
static constexpr V Mint::mod()
static constexpr std::uint32_t StaticModInt<M>::modulus
static void DynamicModInt<Id>::set_mod(int m)
```

`mod()` は現在の法を返します。固定法では従来の `PrimeField` と同じく `modulus` でも参照できます。動的法の初期値は 998244353 です。`set_mod(m)` で法を変更できます。

**制約:** `m >= 1`。正でない法を指定すると `std::invalid_argument` を送出します。法を変更したら、それまでの値は使わずに作り直してください。

**計算量:** O(1)。

### コンストラクタ・raw

```text
constexpr Mint()
constexpr Mint(Integer x)
static constexpr Mint Mint::raw(V x)
```

引数を省くと 0 になります。整数を渡すと、負の値も含めて 0 以上 `m` 未満の余りに直します。`raw(x)` はすでに余りの範囲にある値をそのまま格納します。

**制約:** `raw(x)` は `0 <= x < m`。範囲外なら `std::out_of_range` を送出します。

**計算量:** O(1)。

### val・value

```text
constexpr V Mint::val() const
constexpr std::uint32_t StaticModInt<M>::value() const
```

0 以上 `m` 未満の余りを整数で返します。固定法の `value()` も同じ余りを返します。

**制約:** 動的法では値を作ったときと同じ法を使います。

**計算量:** O(1)。

### 加減算・乗算・比較

```text
Mint +x, -x, x + y, x - y, x * y
Mint& x += y, x -= y, x *= y, ++x, --x
Mint x++, x--
bool x == y, x != y
```

演算結果を法 `m` で割った余りに直します。前置の増減は更新後の値への参照、後置の増減は更新前の値を返します。比較では余りが等しいかを調べます。

**制約:** 二項演算では同じ型の値同士、またはその型の値と整数を使います。

**計算量:** O(1)。

### pow

```text
constexpr Mint Mint::pow(Integer n) const
```

`x.pow(n)` は `x` の `n` 乗を返します。指数が 0 なら底にかかわらず `Mint{1}` です。

**制約:** `0 <= n <= UINT64_MAX`。負の指数では `std::invalid_argument` を送出します。

**計算量:** O(log(n + 2))。

### inv・除算

```text
constexpr Mint Mint::inv() const
Mint x / y
Mint& x /= y
```

`y.inv()` は `y` に掛けると `Mint{1}` になる値（逆元）を返します。`x / y` は `x * y.inv()` を返します。`x /= y` はその結果で `x` を更新し、`x` への参照を返します。

**制約:** `y` と法が互いに素であれば、合成数を法にしても割れます。逆元が存在しないときは `std::domain_error` を送出します。

**計算量:** O(log(m + 1))。

## 使用例

```cpp
using Mint = sirkit::ModInt998244353;
Mint ways = 1;
for (int i = 1; i <= 3; ++i) ways = ways * (6 - i) / i;
std::cout << ways.val() << '\n'; // 5 個から 3 個選ぶ場合の数は 10。
```

[動的法も使う完全な例](../Examples/modint_example.cpp)・[ABC104 D - We Love ABC の Verify](../Verify/current/submissions/modint_abc104_d.cpp)

[アルゴリズム解説](algorithms/modint.md)
