# Zobrist hash

整数の集合や多重集合を、順序によらない指紋にまとめて比較します。要素の追加と削除のたびに、指紋を定数時間で更新できます。比較する指紋は同じキー対応で作ってください。指紋が異なれば内容も異なります。同じ指紋を持つ異なる内容が存在するため、一致判定には衝突の可能性があります。

## API

### `ZobristHash`

```text
ZobristHash();
explicit constexpr ZobristHash(std::uint64_t seed) noexcept;
```

既定の構築では `std::random_device` から内部の種を選びます。種を指定すると、別のオブジェクトでも同じ種なら同じキー対応を再現できます。コピーには同じキー対応が引き継がれます。

**計算量:** O(1)時間・領域。

### `operator()`

```text
constexpr ZobristHash::Value operator()(std::uint64_t key) const noexcept;
```

キーに対応する指紋を返します。整数キーから直接計算するので、キーの登録や対応表は不要です。負の整数をキーにする場合は `std::uint64_t` に変換し、同じ符号なし値へ変換される入力は同じキーとして扱います。

**計算量:** O(1)。

### `ZobristHash::Value` と比較演算

```text
struct ZobristHash::Value {
    std::uint64_t first = 0;
    std::uint64_t second = 0;
};

constexpr bool operator==(const ZobristHash::Value &, const ZobristHash::Value &) noexcept;
```

2個の64ビット値を持ち、両方が等しいときに `==` が真、どちらかが異なるときに `!=` が真になります。`ZobristHash::Value{}` は空集合・空多重集合の指紋です。

**計算量:** O(1)。

### `^` / `^=`

2つの指紋の各成分をXORします。集合にキーを追加または削除するときに、その指紋を1回XORします。重複がある入力から集合を作る場合は、最初に出現したときだけXORしてください。同じキーを2回XORすると打ち消し合います。盤面では位置と状態の組をキーにし、変更前と変更後の指紋をそれぞれXORできます。

**計算量:** 各O(1)。

### `+` / `+=` / `-` / `-=`

2つの指紋の各成分を法 $2^{64}$ で加減算します。多重集合ではキーを1個追加するたびに加算し、1個削除するたびに減算します。配列の各接頭辞について指紋の和を持つと、差から区間の多重集合の指紋を取得できます。

**計算量:** 各O(1)。

## 使用例

```cpp
const ZobristHash hash(42);
ZobristHash::Value set;
set ^= hash(7);
set ^= hash(3);
set ^= hash(7);
assert(set == hash(3));

auto multiset = hash(3) + hash(3) + hash(7);
multiset -= hash(3);
assert(multiset == hash(3) + hash(7));
```

[完全な使用例](../Examples/zobrist_hash_example.cpp)

集合の照合と、多重集合を加算で照合する応用をVerifyに使っています。[Prefix Equality](https://atcoder.jp/contests/abc250/tasks/abc250_e)、[Rearrange Query](https://atcoder.jp/contests/abc367/tasks/abc367_f)

[アルゴリズム解説](algorithms/zobrist_hash.md)では、集合や盤面の指紋を部分的な変更だけで更新する仕組みと、計算量の根拠を説明します。
