# 区間加算後の数列のID

`sirkit::RangeAddStateIds` は全要素が0の数列に区間加算を行い、現れた数列に初出順でIDを付けます。同じオブジェクト内でIDが一致する条件は、すべての要素が法 $2^{64}$ で等しいことです。加算の順序や回数が違っても、ハッシュが衝突しても、この判定は変わりません。

IDの型 `RangeAddStateIds::state_type` は `std::uint32_t` です。初期IDは0で、新しい数列には1から順に番号を振ります。IDを保存しておけば `restore` でその数列に戻り、別の更新を試せます。

## 構築

```text
explicit RangeAddStateIds(std::uint64_t n = 0);
```

長さ $n$ の数列を作ります。`n` は `std::uint64_t` の全範囲を指定できます。省略すると空列です。長さにかかわらず構築は $O(1)$ 時間・領域です。

## add

```text
RangeAddStateIds::state_type add(std::uint64_t first, std::uint64_t last, std::int64_t delta);
```

半開区間 `[first, last)` の各要素に `delta` を加え、更新後のIDを返します。加算は法 $2^{64}$ で行い、負の値も指定できます。

空区間か `delta == 0` なら何も変更せず、現在のIDを $O(1)$ 時間で返します。

`0 <= first <= last <= size()` が必要です。範囲外なら `std::out_of_range` を送出します。新たな状態や内部の節点、区間の端点に割り当てるIDが `std::uint32_t` に収まらない場合は `std::length_error` を送出します。

加算は期待償却 $O(1+\log(n+1))$ 時間で、$q$ 回の加算で使う追加領域は合計 $O(1+q\log(n+1))$ です。1回の加算で長い履歴を照合したり、それまでの全状態を差分木に変換したりする場合があります。

## restore

```text
void restore(RangeAddStateIds::state_type state);
```

現在の数列をID `state` の数列に戻します。後から登録したIDも残り、登録数は変わりません。

このオブジェクトに登録済みのIDを指定します。`state >= state_count()` なら `std::out_of_range` を送出します。復元は $O(1)$ 時間です。

`SKIP_RUNTIME_CHECKS` を定義すると `add` と `restore` の範囲検査を省きます。呼び出し側で範囲を守ってください。IDの上限は引き続き検査します。

## id

```text
RangeAddStateIds::state_type id() const noexcept;
```

現在のIDを $O(1)$ 時間で返します。空列なら常に0です。

## state_count

```text
std::uint64_t state_count() const noexcept;
```

初期列を含め、これまでに現れた異なる数列の個数を $O(1)$ 時間で返します。空列でも初期値は1です。登録済みのIDは `0` から `state_count() - 1` までです。

## size

```text
std::uint64_t size() const noexcept;
```

数列の長さを $O(1)$ 時間で返します。`add` や `restore` で長さは変わりません。

## empty

```text
bool empty() const noexcept;
```

`size() == 0` なら `true` を返します。判定は $O(1)$ 時間です。

## コピーと移動

```text
RangeAddStateIds(const RangeAddStateIds &);
RangeAddStateIds(RangeAddStateIds &&other) noexcept;
RangeAddStateIds &operator=(RangeAddStateIds other) noexcept;
```

長さ、現在のID、登録済みの全状態を引き継ぎます。コピー後の更新は互いに独立です。別々の更新を続けると、同じ番号が異なる数列を表すことがあります。

別のオブジェクトへ移動すると、移動元は長さ0、ID 0、登録数1に戻ります。代入は元の内容を置き換え、自身への参照を返します。

コピー構築はコピー元の使用領域に比例する時間と追加領域を使います。移動構築は $O(1)$ 時間・追加領域です。代入にはさらに代入先の元の内容を破棄する費用がかかります。値渡しの引数をコピーする際にメモリ確保が失敗すると、代入の前に例外が発生します。

## 使用例

全体に3を足した後、初期列に戻って同じ区間を二つに分けて更新します。分けて更新したときに新たに登録されるのは途中の `{3, 0, 0, 0}` だけです。全体に3を足した状態に戻っても、途中のID `first` を使って再びその数列に戻れます。

```cpp
sirkit::RangeAddStateIds states(4);
const auto whole = states.add(0, 4, 3); // {3, 3, 3, 3}
states.restore(0);
const auto first = states.add(0, 1, 3); // {3, 0, 0, 0}
const auto split = states.add(1, 4, 3); // {3, 3, 3, 3}
assert(split == whole && states.state_count() == 3);
states.restore(first);
assert(states.id() == first);
```

[完全な使用例](../Examples/range_add_state_ids_example.cpp) ／ [Verify](../Verify/current/submissions/range_add_state_ids.cpp)

[アルゴリズム解説](algorithms/range_add_state_ids.md)
