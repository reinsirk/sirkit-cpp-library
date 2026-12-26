# 有限オートマトン（DFA）の学習

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/dfa.hpp) · [テスト](tests/dfa.cpp)

短い文字列を判定する愚直解から、長い文字列も1文字ずつ読んで判定できる DFA を作ります。

[テンプレートの設定](#テンプレートの設定) · [全オプション](#dfalearningoptions) · [エラーの読み方](#上限に達したとき)

**二進文字列に `101` が含まれるか判定する例**では、[生成プログラムの原本](template/dfa/dfa_generate.cpp)をもとに、`Auto/work/dfa/dfa_generate.cpp` の次の4か所を編集します。[ビルド手順](README.md#テンプレートから解答を作る)も参照してください。

## テンプレートの設定

**DFA のテンプレートでは `state_bound` が必須です。** 上限が分からなくても、候補が誤る入力を自分で探せるなら [`learn_dfa`](#反例を探す関数を渡す) を使えます。[自動DP](weighted_automaton.md#オプション)のように、引数を省くだけで上限を自動探索する機能はありません。

```cpp
constexpr std::string_view alphabet = "01";
constexpr std::size_t state_bound = 4;
constexpr std::size_t max_length = 6;

bool brute(std::string_view word)
{
    return word.find("101") != std::string_view::npos;
}
```

- **`alphabet`** に、入力に現れる文字を1回ずつ並べます。1バイトを1文字として扱います。同じ文字を2回書くと `std::invalid_argument` になります。
- **`brute`** は、文字列が条件を満たすときに `true` を返す愚直解です。空文字列の答えも必要です。判定条件を変えたら、次の2つの上限も見直します。
- **`state_bound`** は、正しく判定するために必要な状態数の上限です。`101` の例では「まだ一致していない」「末尾が `1`」「末尾が `10`」「すでに `101` が現れた」の4状態で足ります。小さすぎると、生成に成功しても正しさを保証できません。
- **`max_length`** は、学習と検証で1回の `brute` に渡せる最大バイト数です。時間内に答えられる長さを指定します。上限を超える問い合わせが必要になると生成を中止します。完成した `accepts` には、もっと長い文字列も渡せます。

### なぜ4状態で6文字まで調べるのか

`learn_bounded_dfa` は、候補が正しいかを確かめるために、長さ `state_bound + 候補の状態数 - 2` までの文字列を短い順に調べます。この例の最終候補は4状態なので、4 + 4 − 2 = 6 です。二進文字列は空文字列を含めて 1 + 2 + 4 + 8 + 16 + 32 + 64 = 127 通りあります。

```text
4 states, 127 queries, max length 6
```

ビルド時の表示は順に、完成した状態数、実際に愚直解を呼んだ回数、渡した最長の文字列のバイト数です。この例で `max_length = 5` にすると、6文字の検証に進めず止まります。長さの上限を増やす前に、`state_bound` を必要以上に大きくしていないか確認してください。

## DfaLearningOptions

テンプレートでは、`max_length` を `max_word_length` に渡します。ほかの設定も変更するときは、`dfa_generate.cpp` の `learn_bounded_dfa` の呼び出しを次のように書き換えます。

```cpp
sirkit::synthesis::DfaLearningOptions options;
options.max_word_length = max_length;
options.max_oracle_calls = 500;
const auto result = sirkit::synthesis::learn_bounded_dfa(
    alphabet, state_bound, brute, options);
```

### `max_states`　候補に使える状態数（既定値 256）

学習中に作る DFA の状態数を制限します。`learn_bounded_dfa` では `state_bound` と `max_states` の小さい方が上限です。例えばテンプレートでは、256と4の小さい方を使うので、候補は最大4状態です。

### `max_oracle_calls`　愚直解を呼べる回数（既定値 1,000,000）

学習と検証の合計です。同じ文字列の答えは保存して再利用するため、何度調べても1回と数えます。上の `500` は設定例です。

### `max_word_length`　1回に渡せる長さ（既定値 128 バイト）

API で省略すると128バイト、テンプレートでは `max_length` で指定した6バイトです。0なら空文字列だけを許します。照合を途中で打ち切って候補を採用する機能はありません。

### `max_table_cells`　学習用の表の大きさ（既定値 1,000,000 セル）

接頭辞と接尾辞を組み合わせて答えを記録する表に使います。接頭辞数 × 接尾辞数 ×（文字の種類数 + 1）が上限を超えると停止します。メモリが限られているときは小さくします。保存した文字列などのメモリは別に必要です。

### `exact_equivalence`　反例の探索で全入力の一致を保証できるか（既定値 `false`）

[反例を探す関数を自分で渡す場合](#反例を探す関数を渡す)だけ使います。`true` は、反例がなければ全入力で一致すると呼び出し側が保証する指定です。検査する入力は増えません。テンプレートの `learn_bounded_dfa` ではこの値を使いません。

### 上限に達したとき

上限を超えると `std::length_error` が発生します。ビルドログで `DFA` に続く文言を確認してください。

- `membership query budget exhausted` なら、`max_word_length` または `max_oracle_calls` を確認します。
- `equivalence word budget exhausted` なら、候補の検証に必要な長さが `max_word_length` を超えています。
- `state budget exhausted` なら、`max_states` と、指定していれば `state_bound` を確認します。
- `observation table budget exhausted` なら、`max_table_cells` を確認します。

## 学習結果の読み方

どちらの関数も `DfaLearningResult` を返します。

- `result.automaton.accepts(word)` で文字列を判定します。文字集合に含まれない文字があると `std::invalid_argument` になります。
- `result.assurance` は正しさの保証を表します。`learn_bounded_dfa` の `proven` は、指定した状態数の上限が正しいことが前提です。
- `result.oracle_calls` は学習器が愚直解を呼んだ回数、`result.maximum_query_length` はその最長バイト数です。
- `result.equivalence_calls` は、候補と愚直解の答えが違う入力を探した回数です。最後に違いが見つからなかった回も含みます。

## 状態数の上限を渡す

```cpp
DfaLearningResult learn_bounded_dfa(std::string_view alphabet, std::size_t state_bound,
                                   Membership&& membership, DfaLearningOptions options = {});
```

`membership` はテンプレートの `brute` に当たります。状態数の上限が正しければ、最小の DFA を返します。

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

```cpp
DfaLearningResult learn_dfa(std::string_view alphabet, Membership&& membership,
                           Equivalence&& equivalence, DfaLearningOptions options = {});
```

`alphabet` と `membership` の意味は `learn_bounded_dfa` と同じです。`equivalence` の中で直接呼ぶ愚直解には、学習器の回数や長さの制限は適用されません。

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
