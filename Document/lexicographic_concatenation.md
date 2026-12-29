# 並べ替えた文字列の辞書順連結

すべての語を 1 回ずつ使って連結します。辞書順で最小になる語の並びと、全順列の中で 2 番目に小さい文字列を求められます。[本体](../String/Lexicographic_Concatenation.cpp)

入力の `words` には空文字列や同じ語を含められます。比較には符号なしバイト順を使います。どちらの関数も入力を書き換えず、呼び出し後に入力への参照を保持しません。

## 最小の連結を作る順序

```text
std::vector<std::size_t> lexicographic_concatenation_order(
    std::span<const std::string_view> words);
```

連結結果が最小になるように、元の添字を 0 始まりで並べて返します。該当する並びが複数あればそのうちの 1 つを返します。入力が空なら結果も空です。

語数を $n$、総バイト数を $L$ とします。$L$ は `INT_MAX-2` 以下にしてください。時間は $O(n+L+1)$、戻り値を含めた領域は $O(n+1)$ です。

## 辞書順で 2 番目の連結結果

```text
std::optional<std::string> second_lexicographic_concatenation(
    std::span<const std::string_view> words);
```

添字の順列ごとに連結結果を 1 回ずつ数え、辞書順で 2 番目の文字列を返します。例えば `"a"` と `"aa"` はどちらを先に置いても `"aaa"` なので、2 番目も `"aaa"` です。

2 語未満なら長さを検査せずに `std::nullopt` を返します。2 語以上では総バイト数 $L$ を `INT_MAX-2` 以下にしてください。時間は $O(n+L+1)$、長さ $L$ の戻り値を除く追加領域は $O(n+1)$ です。

通常版ではどちらの関数も、読み取る総バイト数が上限を超えると `std::length_error` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると上限の検査を省きます。

## 使用例

```cpp
const std::array<std::string_view, 3> words{"b", "aab", "a"};
const auto order = sirkit::lexicographic_concatenation_order(words);    // {2, 1, 0}
const auto second = sirkit::second_lexicographic_concatenation(words);  // "aabab"
```

添字 2、1、0 の順に連結すると、最小の文字列 `"aaabb"` ができます。

[実行できる使用例](../Examples/lexicographic_concatenation_example.cpp) ／ [Verify](../Verify/current/submissions/lexicographic_concatenation_second.cpp)

`SubstringComparison` を使う場合は[部分文字列比較](substring_comparison.md) の本体も読み込んでください。

[アルゴリズム解説](algorithms/lexicographic_concatenation.md)
