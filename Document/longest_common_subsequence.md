# 最長共通部分列

二つの文字列から文字を順序どおりに選び、両方に作れる最長の文字列を1つ返します。選ぶ文字は連続している必要がありません。

```cpp
auto answer = sirkit::longest_common_subsequence("abcde", "ace");
assert(answer == "ace");
```

## `longest_common_subsequence`

```text
std::string longest_common_subsequence(std::string_view a, std::string_view b);
```

同じ長さの答えが複数あれば、そのうちの1つを返します。たとえば `"ab"` と `"ba"` では長さ1の `"a"` と `"b"` が候補です。共通する文字がなければ空文字列です。添字の対応が必要な場合は、返された文字列を先頭から両方の入力に順に照合すれば、それぞれの入力で1組ずつ復元できます。文字列の長さを $n,m$ として $O(nm+1)$ 時間・$O(\min(n,m)+\log(\max(n,m)+1))$ 領域です。

[使用例](../Examples/longest_common_subsequence_example.cpp) ／ [Verify](../Verify/current/submissions/lcs_sequence.cpp)

[アルゴリズム解説](algorithms/longest_common_subsequence.md)
