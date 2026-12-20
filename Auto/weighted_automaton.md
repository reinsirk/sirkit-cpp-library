# 重み付きオートマトンで文字列の答えを計算する

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/weighted_automaton.hpp) · [テスト](tests/weighted_automaton.cpp)

## 文字列の愚直解から評価関数を作る

例として、`a` が先、`b` が後になるように2つの位置を選ぶ方法を数えます。`aabbb` では前の2個の `a` と後ろの3個の `b` を組み合わせるので、答えは6通りです。C++20に対応したコンパイラを用意し、以下は `Auto/` があるリポジトリのルートで実行します。

### 1. 愚直解と引数を用意する

使う関数は `sirkit::synthesis::recover_weighted_automaton` です。短い文字列なら正しい答えを返せる関数（愚直解）を渡すと、Auto がその関数を何度も呼び、1文字ずつ読んで答えを計算する方法を探します。戻り値の `automaton` に文字列を渡すと、その計算方法で答えを求められます。

```text
recover_weighted_automaton<Field>(alphabet, oracle, options = {})
recover_weighted_automaton<Field>(alphabet, state_bound, oracle, options = {})
    -> WeightedRecovery<Field>
```

`Field` は答えの計算に使う型です。ここでは 998244353 で割った余りを求めるので、`PrimeField<998244353>` を使います。上限が分からない場合は、文字集合と愚直解だけで始められます。

```cpp
namespace synth = sirkit::synthesis;
using Field = synth::PrimeField<998244353>;

// brute は位置の組を全探索して答えを返す関数。実装は手順2にあります。
auto result = synth::recover_weighted_automaton<Field>("ab", brute);
auto answer = result.automaton.evaluate("aabbb").value();  // 6
```

上限が3と分かっている場合は `recover_weighted_automaton<Field>("ab", 3, brute)` と書けます。以下は上限を指定した場合の引数順です。

| 引数 | この例で渡すもの | 自分の問題で用意するもの |
| --- | --- | --- |
| 1. `alphabet` | `"ab"` | 入力に使える文字を1バイトずつ重複なく並べた `std::string_view`。二進文字列なら `"01"`。 |
| 2. `state_bound` | `3` | 1文字読むごとに更新する値が何個あれば足りるか。その上限を `std::size_t` で渡す。入力の長さが10万でもこの例では3。 |
| 3. `oracle` | `brute` | 語を1つ受け取り、その答えを返す関数。型は `Field(std::string_view)`。空文字列にも答え、同じ語には常に同じ値を返す。 |
| 4. `options` | 省略可 | `WeightedRecoveryOptions`。追加で照合したい語があれば、下の例のように `validation_words` に指定する。 |

#### 自分の問題で上限を決めるには

途中まで読んだ時点で覚えておく値を書き出します。各文字を読んだ後の値と最後の答えが、覚えた値に定数を掛けて足すだけで求まるか確かめます。定数を足すために使う `1` も1成分です。

この問題なら `A` をこれまでの `a` の個数、`P` をこれまでに作れた `ab` の組数とします。初期値は `(1, 0, 0)` です。

| 読む文字 | 更新後の3成分 | 理由 |
| --- | --- | --- |
| `a` | `(1, A + 1, P)` | 将来の組の先頭に使える位置が1つ増える。 |
| `b` | `(1, A, P + A)` | これまでの各 `a` と今の `b` を組にできる。 |

最後に `P` を返せばよいので上限は3です。同じ文字集合でも、単に `a` の個数を求めるなら `(1, A)` の2成分で足ります。これらの更新式を Auto に渡す必要はありません。下の `brute` は位置の組を全探索します。

#### 上限を省略したときに調べる範囲

Auto は上限を1から1ずつ増やし、問い合わせたすべての答えと一致する最初のモデルを返します。この例では上限1と2で常に0を返す候補ができますが、検証語 `"ab"` の答えは1なので、上限3まで進みます。`result.automaton.state_count()` で得られた成分数を確認できます。

- 空文字列と各1文字を必ず調べます。さらに文字集合の順に短い語から、長さ4以下、空文字列と各1文字を含めて計128語に達するまで追加します。
- 文字集合が空でなければ長さ5〜12の語を各4個、合計32個生成します。乱数の種は `options.seed`（既定は0）です。愚直解はこの長さにも対応させてください。学習ではさらに長い語を問い合わせる場合があります。
- `validation_words` を指定すると自動生成分に追加されます。どの試行でも同じ語への問い合わせは再利用し、`max_oracle_calls` は全試行の合計に適用します。予算を超えると `std::length_error` になります。

例えば長さ13で初めて1になる関数は、短い語だけでは常に0を返す関数と区別できません。違いが表れる入力を追加できます。

```cpp
constexpr std::array<std::string_view, 1> extra{"aaaaaaaaaaaaa"};
auto threshold = [](std::string_view w) { return Field(w.size() >= 13); };
auto inferred = synth::recover_weighted_automaton<Field>(
    "a", threshold, {.validation_words = extra});
```

文字集合が空の場合を除き、自動探索の結果は `Assurance::empirically_verified` です。未知の語での一致や真の最小次元を保証しません。自動探索で `assume_state_bound = true` や正の `random_suffix_trials` を指定すると `std::invalid_argument` になります。

### 2. 候補を復元してヘッダーに出力する

次のコードを `learn_ab.cpp` に保存します。第3引数には関数そのものを渡します。例えば Auto が `brute("ab")` を呼ぶと1、`brute("ba")` や `brute("")` を呼ぶと0が返ります。第4引数で `"aabbb"` と `"baabbab"` も照合します。

```cpp
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/weighted_automaton.hpp>

#include <array>
#include <cstddef>
#include <iostream>
#include <string_view>

namespace synth = sirkit::synthesis;
using Field = synth::PrimeField<998244353>;

Field brute(std::string_view word)
{
    Field answer = 0;
    for (std::size_t i = 0; i < word.size(); ++i)
        for (std::size_t j = i + 1; j < word.size(); ++j)
            if (word[i] == 'a' && word[j] == 'b') answer += 1;
    return answer;
}

int main()
{
    constexpr std::size_t state_bound = 3;
    constexpr std::array<std::string_view, 2> validation{"aabbb", "baabbab"};
    auto result = synth::recover_weighted_automaton<Field>(
        "ab", state_bound, brute, {.validation_words = validation});
    const auto &model = result.automaton;
    std::cerr << model.evaluate("aabbb").value()
              << " (" << model.state_count() << " states)\n";
    std::cout << synth::emit_weighted_automaton_cpp(model);
}
```

```sh
c++ -std=c++20 -O2 -pthread -I Auto/include -I . learn_ab.cpp -o learn_ab
./learn_ab > weighted_evaluate.hpp
```

照合が通ると端末に `6 (3 states)` と表示され、`weighted_evaluate.hpp` ができます。表示の6は `"aabbb"` での評価値、3は復元したモデルが使う成分数です。`model.evaluate(word).value()` で別の語も試せます。

### 3. 生成した関数で入力を解く

生成したヘッダーの冒頭には、生成関数名、[生成元のソース](include/sirkit/synthesis/weighted_automaton.hpp)、状態数と記号数がコメントで入ります。`emit_weighted_automaton_cpp` はモデルの初期ベクトル、記号ごとの遷移行列、最終ベクトルを固定の C++ テンプレートに埋め込みます。この出力処理はローカルで完結し、生成 AI を呼び出しません。

提出用に展開するときも冒頭のコメントを残すと、第三者が生成手順をたどれます。同じ版のツールで再現できるよう、モデルを作ったプログラムや保存したモデルも手元に残してください。コメントが説明するのは評価コードの生成方法です。モデルの作成時刻や作成過程までは証明しません。

`weighted_evaluate.hpp` には評価に必要な定数と関数が入っています。次を同じディレクトリの `use_ab.cpp` に保存し、標準入力から読んだ文字列を評価します。

```cpp
#include "weighted_evaluate.hpp"
#include <iostream>
#include <string>

int main()
{
    std::string word;
    if (!std::getline(std::cin, word)) return 1;
    std::cout << sirkit_synthesized::weighted_evaluate(word) << '\n';
}
```

```sh
c++ -std=c++20 -O2 use_ab.cpp -o use_ab
printf 'aabbb\n' | ./use_ab
```

出力は `6` です。評価関数には指定したアルファベットだけからなる語を渡します。戻り値は指定した素数を法とした値です。提出用に1ファイルへまとめる場合は `#include "weighted_evaluate.hpp"` の行をヘッダーの中身に置き換えます。生成した関数は標準C++のヘッダーだけでビルドできます。

### Field はどの型を使えばよいか

`recover_weighted_automaton` と `evaluate` には、次の型が使えます。愚直解の戻り値も同じ型にします。

| 用途 | `Field` に指定する型 | 評価結果 `x` の取り出し方 |
| --- | --- | --- |
| 法を取らずに整数で計算する | `std::int64_t` | `x` をそのまま使う |
| 法998244353で数える | `sirkit::synthesis::PrimeField<998244353>` | `x.value()` |
| ACL を使うプログラム内で法998244353で数える | `atcoder::modint998244353` | `x.val()` |
| 有理数で厳密に計算する | `sirkit::Fraction` | `x.numerator()` と `x.denominator()` |

どの型もモデルを保存し、読み込んでから C++ ヘッダーを生成できます。手順2の例を ACL で試すなら、`#include <atcoder/modint>` を追加し、`using Field = atcoder::modint998244353;` に変更して、`.value()` を `.val()` に替えます。復元中に逆元を使うので、法には素数を指定します。動的に法を設定する型では、モデルを使い終わるまで法を変えないでください。

整数を指定すると、Auto は途中の割り算を `sirkit::Fraction` で行い、最後に状態を取り直して係数を整数にします。例えば、初期値が2で `a` のたびに2を足し、`b` のたびに3を引く得点は常に整数です。ところが `a` による変化を1単位とすると、`b` の変化は −3/2 単位になります。そこで1点を1単位として表せるように基底を変えます。

整数版では愚直解の戻り値とモデルの係数、評価中の各積と和が指定した整数型に収まる必要があります。復元中の分数や `sirkit::Fraction` 版では、各演算の既約分数の分子と分母が `int64_t` に収まる必要があります。範囲を超えると `std::overflow_error`、整数で表せない出力を検出すると `std::domain_error` が出ます。愚直解の中のオーバーフローは呼び出し側で防いでください。

### 整数で復元して保存する例

次のプログラムを `score.cpp` として保存します。入力が `"bbb"` なら、得点は `2 - 3 × 3 = -7` です。学習したモデルをテキストに変換し、読み込み直したモデルで答えを確かめてから、評価用ヘッダーを出力します。

```cpp
#include <sirkit/synthesis/weighted_automaton.hpp>
#include <cstdint>
#include <iostream>
#include <string_view>

int main()
{
    namespace synth = sirkit::synthesis;
    using Score = std::int64_t;
    const auto brute = [](std::string_view word) -> Score {
        Score score = 2;
        for (char c : word) score += c == 'a' ? 2 : -3;
        return score;
    };
    // 定数1と現在の得点の2成分で足りる。
    auto result = synth::recover_weighted_automaton<Score>("ab", 2, brute);
    auto text = synth::serialize_weighted_automaton(result.automaton);
    auto model = synth::deserialize_weighted_automaton<Score>(text);
    std::cerr << model.evaluate("bbb") << '\n';
    std::cout << synth::emit_weighted_automaton_cpp(model);
}
```

```sh
c++ -std=c++20 -O2 -pthread -I Auto/include -I . score.cpp -o score
./score > weighted_evaluate.hpp
```

端末に `-7` が表示されます。上の `use_ab.cpp` を新しいヘッダーで再コンパイルすると、同じ呼び出し方で整数の得点を求められます。後日モデルを再利用するには `text` の内容をファイルに保存し、次回はファイル全体を文字列として読み込んで `deserialize_weighted_automaton<Score>` に渡します。

### 自分の問題に置き換える

1. `brute` の本体を自分の愚直解に替えます。問題の標準入力を読む処理がある場合は、計算部分を `brute(word)` として取り出します。
2. `"ab"` を実際のアルファベットに置き換え、文字を読むたびに更新する成分を数えて `state_bound` を決めるか、上限を省略して自動探索します。素数を変えるときは `Field` の定義を変更します。
3. 空文字列や、入力の順番によって答えが変わる語などを `validation_words` に入れます。上限の指定方法と照合結果から、[候補の保証](README.md#候補を採用する前に確認する)を確かめます。

`state_bound` が小さすぎる例も試せます。上の `learn_ab.cpp` で `state_bound` を2にすると、学習時に調べるのは空文字列、`"a"`、`"b"` だけで、答えはすべて0です。照合用の語を省くと常に0を返す候補が得られます。上のコードでは `"aabbb"` の答えが6なので、不一致を検出して `std::domain_error` が出ます。このように、候補の違いが答えに出る語を照合用に入れます。詳しい制約は[線形オートマトンと DP の復元](#線形オートマトンと-dp-の復元)を参照してください。

## 線形オートマトンと DP の復元

```text
recover_weighted_automaton<Field>(alphabet, oracle, options = {})
recover_weighted_automaton<Field>(alphabet, state_bound, oracle, options = {})
    -> WeightedRecovery<Field>
```

文字を1個読むたびに状態ベクトルに対応する行列を掛け、最後に出力ベクトルとの積を取る表現を復元します。この計算を `f(w) = α M(w) η` と書きます。

- `Field` は答えと状態に使う型です。例えば法998244353で数えるなら `PrimeField<998244353>` を使います。
- `alphabet` には使う文字を1バイトずつ重複なく並べます。例えば `"ab"` は `a` と `b` の2文字を許します。
- `state_bound` には全入力の答えを再現できる線形表現の次元の上限を渡します。各文字を読んだ後の更新と最後の答えを、それぞれ線形に計算できる状態を考えて成分を数えます。定数を足す更新に必要な成分 `1` も数えます。3成分で書けるなら上限は3で、より少ない成分で表せる場合は `automaton.state_count()` が3を下回ります。
- `oracle` には `std::string_view` を受け取り `Field` の答えを返す関数を渡します。空文字列にも答えられ、同じ語には常に同じ値を返す必要があります。
- `options` は `WeightedRecoveryOptions` です。上限の指定時は学習中に照会した語、上限の省略時はさらに自動生成した語でも一致を確認します。確認に使う語を追加するには `validation_words` を指定します。

`result.automaton` は初期ベクトル、遷移行列、出力ベクトルを持ち、`evaluate(w)` で語を評価できます。`result.assurance` は保証の範囲、`oracle_calls` は実際に愚直解を呼んだ回数、`maximum_query_length` は照会した最長の語のバイト数です。

### 上限と照合の設定

上限を指定する呼び方では、第2引数の `state_bound` は成分数の上限です。第4引数の `options` では、その上限を正しいと仮定するかどうかと、追加でどの文字列を照合するかを指定します。

**上限を仮置きした場合**は、手順2のように `validation_words` だけを指定します。`options.assume_state_bound` の既定値は `false` です。`result.assurance` が `Assurance::empirically_verified` なら、愚直解に問い合わせたすべての文字列で答えが一致しています。

**上限を証明できた場合**は、手順2の呼び出しを次のように書き換えられます。部分列 `ab` の例では、どんな長さの入力でも `(1, A, P)` の3成分で計算できることを手順1で確かめました。

```cpp
auto result = synth::recover_weighted_automaton<Field>(
    "ab", state_bound, brute,
    {.assume_state_bound = true, .validation_words = validation});
```

`true` を指定すると、Auto は呼び出し側が示した上限を前提にします。既定の方法で短い接尾辞をすべて調べると、その前提のもとで全入力に対して正しい最小次元のモデルが得られ、`result.assurance` は `Assurance::proven` になります。Auto 自身が上限の正しさを検証するわけではありません。文字集合が空の場合は空文字列だけを調べればよいので、指定を省略しても `proven` です。

観測できた独立な状態が上限を超えた場合や、照会した答えとモデルが食い違った場合は `std::domain_error` が出ます。上限が小さいと、照会した語だけで一致する候補が返ることもあります。上限0で返せるのは、常に0を返すモデルだけです。

上限を `D`（1以上）とすると、既定では長さ `D-1` 以下の語を接尾辞として全列挙します。アルファベットが `"ab"` なら、上限3で7個、上限4で15個です。`max_suffixes`、`max_oracle_calls`、`max_word_bytes`、`max_matrix_elements` でそれぞれ接尾辞数、照会数、語の保存量、行列などの要素数を制限でき、制限を超えると `std::length_error` が出ます。

`random_suffix_trials` を正にすると `seed` を使って接尾辞を抽出します。この設定と `assume_state_bound = true` の併用はできません。`oracle_threads` の既定値は1です。増やす場合は愚直解を複数スレッドから同時に呼べるようにしてください。

### 復元の仕組みと計算量

接頭辞を `u`、接尾辞を `v` とする Hankel 行列の要素 `H[u,v]` に `f(uv)` を置きます。目標の状態次元が高々 `D` なら、長さ `D-1` 以下の接尾辞で到達状態を観測する成分を張れます。長さを1ずつ増やすと観測部分空間も広がり、新しい方向が増えなかった時点で文字による遷移を追加しても広がりません。

そこで各接頭辞を、短い接尾辞すべてに対する値の列で表します。既知の行の一次結合になる接頭辞については、その先の遷移も一次結合で得られるので探索を打ち切れます。独立な行だけを伸ばし、文字を1個加えた結果を基底に戻す線形方程式から遷移行列を求めます。Hankel 行列の階数が表現の最小次元になるため、仮定を満たせば `assume_state_bound = true` で求めた状態数は最小です。

アルファベットの大きさを `k`、復元次元を `r`、長さ `D-1` 以下の接尾辞の個数を `K` とします。基底構築で照会する語は追加の確認用入力を除き高々 `(1+kr)K` 個です。同じ語の値は再利用します。行の消去と遷移の構成には `O((1+kr)K(1+r) + (k+1)r³)` 回の体演算を使います。密行列による1語の評価は語長 `L` に対して `O((1+L)(1+r²))` 時間です。

復元後は照会済みの語をすべて照合します。語が多く、接頭辞ごとの状態を保存できる場合は、語を辞書順に並べて共通接頭辞までの状態を使い回します。語数を `q`、総バイト数を `b`、異なる空でない接頭辞の個数を `u` とすると、辞書順の整列と照合に `O(q+b+ur²+qr)` 時間かかります。接頭辞ごとの状態が領域上限に収まらない場合や語が少ない場合は、2本の作業用ベクトルで語を順に照合します。 [文字列の基数ソート](../String/String_Radix_Order.cpp)

ある1語 `w` だけで 1 を返す関数は次元 `|w|+1` の表現を持ちます。値の照会だけで零関数かどうかを判定する決定的な手順は、長さ `D-1` 以下の語をすべて照会する必要があります。未照会の語が1つでも残ると、その語でだけ値が 1 の関数を区別できないからです。したがって最悪でも `K` 回の照会が必要です。

整数版では有理数上での復元後に、分数を含む遷移の行を基底の整数結合で表せるようにします。整数部分を除いた行を互除法で1成分にまとめ、その成分の分母で対応する基底ベクトルを割ります。これに合わせて初期値、出力、全遷移を変換するので、各語の答えは変わりません。1回の基底の加減算または拡大には `O(1+(k+1)r)` 回の演算が別途必要です。

### モデルの保存とヘッダー出力

- `serialize_weighted_automaton(model)` は文字列を返します。係数の種類、アルファベット、初期値、出力、遷移行列を保存します。
- `deserialize_weighted_automaton<T>(text, max_elements = 4'000'000)` の `T` には保存時と同じ型を指定します。整数の幅や法が違うと `std::invalid_argument`、係数の総数が上限を超えると `std::length_error` が出ます。同じ法の `PrimeField` と ACL modint は相互に読み込めます。従来の `deserialize_weighted_automaton<998244353>(text)` も使えます。
- `emit_weighted_automaton_cpp(model)` は `sirkit_synthesized::weighted_evaluate(word)` を定義する文字列を返します。整数版は同じ幅の符号付き整数、剰余版は `std::uint32_t` を返し、どちらも標準 C++ だけで動きます。分数版は `sirkit::Fraction` を返すので、コンパイル時は `Math/Fraction.cpp` を参照できるようにします。

いずれも係数の読み書きに `O(1+k+r+kr²)` 時間と領域を使います。復元に用いた前提や保証は利用側で管理してください。 [maspy による解説](https://maspypy.com/ecottea_dp_estimate_method)・[Beimel ほかの論文](https://doi.org/10.1145/337244.337257)・[Worrell の解説](https://www.cs.ox.ac.uk/james.worrell/MA-learning.pdf)
