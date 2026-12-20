# 有限オートマトン（DFA）の学習

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/dfa.hpp) · [テスト](tests/dfa.cpp)

文字列を受け取って真偽を返す関数から、1文字ずつ読んで判定できる機械を作ります。状態数に上限を付けられるなら最初の関数、候補の誤りを探す関数を自分で用意できるなら2番目を使います。

```text
learn_bounded_dfa(alphabet, state_bound, membership, options = {}) → DfaLearningResult
learn_dfa(alphabet, membership, equivalence, options = {}) → DfaLearningResult
```

- `alphabet` は使用する文字を重複なく並べた `std::string_view` です。1バイトを1文字と数えます。
- `membership` は `std::string_view` を受け取り、受理するなら `true` を返します。空文字列も判定できるようにします。
- `options` は `DfaLearningOptions` です。省略時は候補の状態数が最大256、照会する文字列の長さが最大128バイトです。

## 状態数の上限を渡す

`learn_bounded_dfa(alphabet, state_bound, membership, options)` の `state_bound` には、目標の言語を受理できる完全 DFA の状態数の上限を1以上で渡します。例えば `a` の個数が偶数かを判定するなら、偶数・奇数の2状態で足りるので `2` です。遷移を埋めるために拒否専用の状態を置く場合は、その状態も数えます。`options.max_states` は探索中の候補に許す状態数の上限です。学習結果の保証は目標の DFA が `state_bound` 以下という仮定に基づきます。

```cpp
#include <sirkit/synthesis/dfa.hpp>
#include <algorithm>
#include <iostream>
#include <string_view>

int main()
{
    const auto membership = [](std::string_view word) {
        return std::ranges::count(word, 'a') % 2 == 0;
    };
    const auto result = sirkit::synthesis::learn_bounded_dfa("ab", 2, membership);
    std::cout << result.automaton.accepts("abba") << ' '
              << result.automaton.accepts("abb") << '\n'; // 1 0
}
```

`result.automaton.state_count()` は状態数です。`result.automaton.write_dot(std::cout)` で遷移図を DOT 形式で出力できます。

## 反例を探す関数を渡す

`equivalence` は候補の `const Dfa&` を受け取り、候補と愚直解で答えの違う文字列を1つ返します。反例が見つからなければ `std::nullopt` を返します。空文字列が反例なら、値を持つ `std::optional<std::string>` に空文字列を入れて返します。

```cpp
#include <sirkit/synthesis/dfa.hpp>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

int main()
{
    namespace synth = sirkit::synthesis;
    const auto membership = [](std::string_view s) { return s.ends_with("ab"); };
    const auto check = [&](const synth::Dfa &candidate) -> std::optional<std::string> {
        for (std::string word : {"", "a", "b", "ab", "ba", "aab", "abb"})
            if (candidate.accepts(word) != membership(word)) return word;
        return std::nullopt;
    };
    const auto result = synth::learn_dfa("ab", membership, check);
    std::cout << result.automaton.accepts("ab") << ' '
              << result.automaton.accepts("ba") << '\n'; // 1 0
}
```

この例で確認するのは7語だけなので `result.assurance` は `unverified` です。全入力での一致を判定できるときだけ、第4引数に `{.exact_equivalence = true}` を渡します。その前提のもとで最小 DFA が得られます。候補と愚直解の答えが同じ語を反例として返すと `std::invalid_argument` になります。

## 仕組みと計算量

接頭辞のあとに異なる接尾辞を付け、その真偽の組を表の1行にします。次の1文字を付けても表に同じ行があるよう接頭辞を増やし、今は同じ行でも1文字延ばすと区別できる状態があれば、その違いを表す接尾辞を足します。候補と目標で答えが異なる語が出たときは、その接頭辞を足すことで次の候補に反例を取り込みます。状態数 `n` と最長反例長 `L` に対して、等価性照会の内部コストを除く操作は多項式時間です。

上限を渡す方法では、状態数上限から必要な長さの語をすべて調べて等価性照会を代替します。2つの DFA の状態を合わせて `N` 個とすると、受理・非受理の分類を遷移先の分類で繰り返し細分できるのは高々 `N-2` 回です。したがって差があれば、長さがこの上限以下の語で見つかります。状態数上限を緩くすると照会数は指数的に増えます。 [Angluin の原論文](https://doi.org/10.1016/0890-5401(87)90052-6)
