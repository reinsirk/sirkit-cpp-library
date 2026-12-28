# 最短共通超文字列

入力した全ての語を、連続した部分文字列として含む最短の文字列を求めます。長さだけが必要なら `shortest_common_superstring_length` を使うと、出力文字列の確保とコピーを省けます。

語はバイト列として扱い、途中の `'\0'` も比較します。各 `std::string_view` の参照先は、呼び出しが終わるまで有効な領域に限ります。

- $N$ は入力の語数、$S$ は合計バイト数です。空の語や重複を取り除く前の値を使います。
- $K$ は空の語と重複を除き、さらに他の語の連続部分文字列になっている語を除いた後の語数です。

## `shortest_common_superstring`

```text
std::string shortest_common_superstring(std::span<const std::string_view> words)
```

全ての語を含む最短の文字列を一つ返します。答えが複数あるとき、どれを返すかは保証しません。入力が空、または全て空の語なら空文字列を返します。

$N \le 20$ かつ $S \le 2^{32}-1$（`UINT32_MAX`）が必要です。上限を超えると `std::length_error` を送出します。

時間は $O(1+N+NS+K^2 2^K)$、戻り値を含む領域は $O(1+S+N^2+K2^K)$ です。

## `shortest_common_superstring_length`

```text
std::size_t shortest_common_superstring_length(std::span<const std::string_view> words)
```

`shortest_common_superstring(words).size()` と同じバイト数を返します。入力が空、または全て空の語なら答えは 0 です。

$N \le 20$ かつ $S \le 2^{32}-1$（`UINT32_MAX`）が必要です。上限を超えると `std::length_error` を送出します。

時間は $O(1+N+NS+K^2 2^K)$、追加領域は $O(1+S+N^2+K2^K)$ です。

## 設定

`SKIP_RUNTIME_CHECKS` を定義しても、両関数は語数と合計長の上限を検査します。

x86-64 で GCC・Clang を使う場合、AVX2 向けの処理の対象は 8 語以上の連結成分です。実行時に CPU が AVX2 に対応しているかを判定します。`SIRKIT_DISABLE_SIMD` を定義すると、CPU の判定と AVX2 向けの処理を省けます。

## 使用例

```cpp
const std::array<std::string_view, 3> words{"snuke", "kensho", "uk"};
const auto text = sirkit::shortest_common_superstring(words);
assert(text == "snukensho");
assert(sirkit::shortest_common_superstring_length(words) == 9);
```

[実装](../String/Shortest_Common_Superstring.cpp)・[使用例の全体](../Examples/shortest_common_superstring_example.cpp)・[同梱する文字列検索の API](prefix_function.md)

[アルゴリズム解説](algorithms/shortest_common_superstring.md)
