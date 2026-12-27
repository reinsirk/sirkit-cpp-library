# 区間の追加・削除と1点での最大値・最小値

[DynamicIntervalExtremum](../DataStructure/Dynamic_Interval_Extremum.cpp) は、指定した点を含む区間の中から、値が最大または最小の区間を選びます。区間ごとに ID があるので、同じ範囲に同じ値を登録しても1件ずつ削除できます。

例えば時間帯ごとに料金を登録し、時刻3で使える最安の料金を調べます。同額なら先に登録した料金が優先されます。

```cpp
sirkit::DynamicIntervalExtremum<int, std::greater<>> prices(6);
prices.insert(1, 5, 120);
const auto sale = prices.insert(3, 6, 90);
prices.insert(2, 5, 90);
const auto first = prices.query(3);  // 料金90、ID 1
prices.erase(sale);
const auto next = prices.query(3);   // 料金90、ID 2
const auto end = prices.query(5);    // std::nullopt
```

## `DynamicIntervalExtremum`

```text
template <class T, class Compare = std::less<>>
class DynamicIntervalExtremum;

explicit DynamicIntervalExtremum(std::size_t n = 0, Compare compare = {});
```

点の番号は $0$ 以上 $n$ 未満です。最初はどの点にも区間を登録していません。$n=0$ でも構築できます。構築には $O(n+1)$ 時間・領域を使います。

値の型 `T` は `std::copy_constructible`、比較器の型 `Compare` は `std::move_constructible` を満たすものとします。比較器は `const` で呼べる狭義弱順序で、`compare(a, b)` が真なら `b` を優先します。既定の `std::less<>` で得られるのは最大値、`std::greater<>` で得られるのは最小値です。どちら向きに比較しても偽なら、小さい ID を選びます。

以下では値の操作と比較を1回 $O(1)$ とし、構築後または最後の `clear()` 以降に追加した区間の総数を $m$ とします。

## `insert`

```text
std::size_t insert(std::size_t l, std::size_t r, T value);
```

半開区間 $[l,r)$ に `value` を登録し、0から順に割り振った ID を返します。$0 \le l \le r \le n$ が必要です。空区間にも ID が付きますが、どの点の候補にもなりません。償却 $O(\log(n+2)\log(m+2))$ 時間です。

## `erase` と `active`

```text
bool erase(std::size_t id);
bool active(std::size_t id) const;
```

どちらも $0 \le \mathrm{id} < m$ が必要です。`erase` はその ID の登録を削除すると `true`、削除済みなら `false` を返します。`active` は現在も登録中なら `true` を返します。各 $O(1)$ 時間です。

## `query`

```text
struct DynamicIntervalExtremum<T, Compare>::Result {
    T value;
    std::size_t id;
};
std::optional<Result> query(std::size_t i);
```

$0 \le i < n$ の点を含む区間の極値と ID を返します。該当する区間がなければ `std::nullopt` です。結果はコピーなので、区間を削除した後も使えます。

内部で削除済みの ID を取り除くため、照会は `const` ではありません。1回の照会で $d$ 件を取り除くと $O(\log(n+2)+d\log(m+2))$ 時間かかります。削除直後は $d$ が大きくなることがあります。取り除く費用を登録時に数えると、照会は償却 $O(\log(n+2))$ 時間です。

## `length`、`size`、`empty`

```text
std::size_t length() const noexcept;
std::size_t size() const noexcept;
bool empty() const noexcept;
```

`length` は点の個数 $n$、`size` は登録中の区間数を返します。`size` は空区間も数えます。`empty` は `size() == 0` と同じ判定です。各 $O(1)$ 時間です。

## `clear` とメモリ

```text
void clear() noexcept;
```

削除済みの区間の値も保持し、後の比較に使うことがあります。ヒープの確保済み領域も含めて、全体で $O(n+1+m\log(n+2))$ の領域が必要です。

`clear` は点の個数と比較器を保ち、区間と履歴をすべて破棄します。次の ID は0に戻るため、以前の ID は使わないでください。時間は $O(n+1+m\log(n+2))$ です。

## コピーと移動

```text
DynamicIntervalExtremum(const DynamicIntervalExtremum &);
DynamicIntervalExtremum(DynamicIntervalExtremum &&other) noexcept;
DynamicIntervalExtremum &operator=(DynamicIntervalExtremum other) noexcept;
```

コピーは $O(n+1+m\log(n+2))$ 時間・領域で、比較器だけを共有します。未回収の削除済み ID も複製するため、後の照会でそれを取り除く費用はコピーごとにかかります。移動構築は $O(1)$ 時間です。移動元は長さ0の空の状態になります。代入には元の内容を破棄する時間もかかります。

## 入力検査と例外

端点、点、ID が範囲外なら `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` で省けるのはこれらの検査だけです。節点の配列が長すぎるときは常に `std::length_error` を送出します。

値のコピーや比較、メモリ確保で例外が発生しても、登録済みの区間と次の ID は変わりません。比較結果は途中で変えず、値の操作や比較の途中で同じ構造を変更しないでください。

[使用例](../Examples/dynamic_interval_extremum_example.cpp) ／ [Verify](../Verify/current/submissions/dynamic_interval_extremum.cpp) ／ [双対セグメント木](dual_segment_tree.md)

[アルゴリズム解説](algorithms/dynamic_interval_extremum.md)
