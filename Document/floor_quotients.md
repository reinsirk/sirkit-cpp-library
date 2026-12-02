# 整数除算の商の列挙

`n/i` を整数除算した商は、異なる `i` で同じになることがあります。商が変わる位置だけをたどると、商の種類や、商ごとにまとめた和を `O(√(n+1))` 時間で求められます。

```cpp
const auto values = sirkit::enumerate_quotients(10); // {1, 2, 3, 5, 10}
```

## `for_each_floor_quotient`

```text
template <class Visit>
void for_each_floor_quotient(std::uint64_t n, Visit &&visit);
```

`1 ≤ i ≤ n` を商が一定の閉区間に分け、`i` の昇順に `visit(first, last, quotient)` を呼びます。`n = 0` では呼びません。時間は各呼び出しを除いて `O(√(n+1))`、追加領域は `O(1)` です。

## `FloorQuotients`

```cpp
const sirkit::FloorQuotients quotients(10);
std::cout << quotients.size() << '\n';                    // 5
quotients.for_each([](auto q) { std::cout << q << ' '; }); // 1 2 3 5 10
```

`FloorQuotients(std::uint64_t n)` は、商を小さい順に列挙するための境界を `O(log(n+2))` 時間で求めます。`size() const` は商の種類数を `std::uint64_t` で返します。取得は `O(1)` です。

`consecutive_count() const` は `⌊√n⌋` を `std::uint64_t` で返します。取得は `O(1)` です。先頭の `⌊√n⌋` 個の商は `1, 2, …, ⌊√n⌋` です。

### 順位を指定して列挙する

```text
template <class Visit> void for_each(Visit &&visit) const;
template <class Visit> void for_each(std::uint64_t first, std::uint64_t last, Visit &&visit) const;
```

`for_each(visit) const` は異なる商を小さい順に一つずつ `visit(quotient)` に渡します。商を保存せずに出力や集計ができ、同じオブジェクトで何度でも列挙できます。`n = 0` なら個数は 0 で、`visit` は呼びません。列挙にかかる時間はコールバックの処理を除いて `O(size()+1)`、追加領域は `O(1)` です。

`for_each(first, last, visit)` は、0 始まりの順位が `[first, last)` に入る商だけを渡します。例えば `n = 10` で `[3, 5)` を指定すると、`5, 10` の順で受け取れます。`first == last` なら呼び出しは 0 回です。`0 ≤ first ≤ last ≤ size()` が必要で、検査有効時に範囲を外れると `std::out_of_range` を投げます。コールバックを除く時間は `O(last-first+1)`、追加領域は `O(1)` です。

## `enumerate_quotients`

```text
std::vector<std::uint64_t> enumerate_quotients(std::uint64_t n);
```

商を重複なしの昇順で返します。`n = 0` のときは空列です。時間と領域は `O(√(n+1))` です。

[使用例](../Examples/floor_quotients_example.cpp) ／ [Verify](../Verify/current/submissions/enumerate_quotients.cpp) ／ [Nyaan の関連実装](https://nyaannyaan.github.io/library/math/enumerate-quotient.hpp)

[アルゴリズム解説](algorithms/floor_quotients.md)
