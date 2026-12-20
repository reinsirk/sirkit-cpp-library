# Auto の使い方

Auto は小さい入力の答えから、同じ答えを出す計算方法を探す C++20 のライブラリです。例えば文字列の答えは、少数の値を更新する DP で計算できることがあります。数列なら先頭の項から漸化式を探せます。

| 求めたいもの | 自分で用意するもの | 手順 |
| --- | --- | --- |
| 文字列に対する個数や得点など | アルファベット、状態次元の上限、文字列の答えを返す関数 | [文字列の愚直解から評価関数を作る](#文字列の愚直解から評価関数を作る) |
| 文字列に対する真偽判定 | アルファベット、状態数の上限または反例を返す関数、真偽を返す愚直解 | [有限オートマトン学習](#有限オートマトン学習) |
| 数列の後続項 | 数列の先頭から連続した項、探索する位数・次数の目安 | [多項式係数の漸化式](#多項式係数の漸化式) |
| 非零項の少ない多項式 | 次数・項数の上限、値を代入する関数 | [疎多項式補間](#疎多項式補間) |
| 区間の集計、窓の更新、並べ方 | 愚直解と学習・照合用の小さな入力 | [区間・増分・貪欲法の合成](synthesis.md) |

## 文字列の愚直解から評価関数を作る

例として、`a` が先、`b` が後になるように2つの位置を選ぶ方法を数えます。`aabbb` では前の2個の `a` と後ろの3個の `b` を組み合わせるので、答えは6通りです。C++20に対応したコンパイラを用意し、以下は `Auto/` があるリポジトリのルートで実行します。

### 1. 愚直解と引数を用意する

まず、答えを法998244353で計算するために、`Field` に `sirkit::synthesis::PrimeField<998244353>` を指定します。次の呼び出しでは、Auto が短い文字列を作ってあなたの関数 `brute` に渡します。長い文字列を調べるのは復元が済んでからです。法を取らない場合は、[整数で復元して保存する例](#整数で復元して保存する例)も参照してください。

```cpp
auto result = synth::recover_weighted_automaton<Field>("ab", 3, brute);
auto answer = result.automaton.evaluate("aabbb").value();  // 6
```

| 引数 | この例で渡すもの | 自分の問題で用意するもの |
| --- | --- | --- |
| 1. `alphabet` | `"ab"` | 入力に使える文字を1バイトずつ重複なく並べた `std::string_view`。二進文字列なら `"01"`。 |
| 2. `state_bound` | `3` | 1文字読むごとに更新する値が何個あれば足りるか。その上限を `std::size_t` で渡す。入力の長さが10万でもこの例では3。 |
| 3. `oracle` | `brute` | 語を1つ受け取り、その答えを返す関数。型は `Field(std::string_view)`。空文字列にも答え、同じ語には常に同じ値を返す。 |
| 4. `options` | 省略可 | `WeightedRecoveryOptions`。追加で照合したい語があれば、下の例のように `validation_words` に指定する。 |

#### Field はどの型を使えばよいか

`recover_weighted_automaton` と `evaluate` には、次の型が使えます。愚直解の戻り値も同じ型にします。

| 用途 | `Field` に指定する型 | 評価結果 `x` の取り出し方 |
| --- | --- | --- |
| 法を取らずに整数で計算する | `std::int64_t` | `x` をそのまま使う |
| 法998244353で数える | `sirkit::synthesis::PrimeField<998244353>` | `x.value()` |
| ACL を使うプログラム内で法998244353で数える | `atcoder::modint998244353` | `x.val()` |
| 有理数で厳密に計算する | `sirkit::Fraction` | `x.numerator()` と `x.denominator()` |

どの型もモデルを保存し、読み込んでから C++ ヘッダーを生成できます。下の例を ACL で試すなら、`#include <atcoder/modint>` を追加し、`using Field = atcoder::modint998244353;` に変更して、`.value()` を `.val()` に替えます。復元中に逆元を使うので、法には素数を指定します。動的に法を設定する型では、モデルを使い終わるまで法を変えないでください。

整数を指定すると、Auto は途中の割り算を `sirkit::Fraction` で行い、最後に状態を取り直して係数を整数にします。例えば、初期値が2で `a` のたびに2を足し、`b` のたびに3を引く得点は常に整数です。ところが `a` による変化を1単位とすると、`b` の変化は −3/2 単位になります。そこで1点を1単位として表せるように基底を変えます。

整数版では愚直解の戻り値とモデルの係数、評価中の各積と和が指定した整数型に収まる必要があります。復元中の分数や `sirkit::Fraction` 版では、各演算の既約分数の分子と分母が `int64_t` に収まる必要があります。範囲を超えると `std::overflow_error`、整数で表せない出力を検出すると `std::domain_error` が出ます。愚直解の中のオーバーフローは呼び出し側で防いでください。

#### 自分の問題で上限を決めるには

途中まで読んだ時点で覚えておく値を書き出します。各文字を読んだ後の値と最後の答えが、覚えた値に定数を掛けて足すだけで求まるか確かめます。定数を足すために使う `1` も1成分です。

この問題なら `A` をこれまでの `a` の個数、`P` をこれまでに作れた `ab` の組数とします。初期値は `(1, 0, 0)` です。

| 読む文字 | 更新後の3成分 | 理由 |
| --- | --- | --- |
| `a` | `(1, A + 1, P)` | 将来の組の先頭に使える位置が1つ増える。 |
| `b` | `(1, A, P + A)` | これまでの各 `a` と今の `b` を組にできる。 |

最後に `P` を返せばよいので上限は3です。同じ文字集合でも、単に `a` の個数を求めるなら `(1, A)` の2成分で足ります。これらの更新式を Auto に渡す必要はありません。下の `brute` は位置の組を全探索します。

上限が分からなければ、小さな値を仮置きして `assume_state_bound` を既定の `false` に保ちます。答えに違いが出そうな語を追加で照合してください。照合に通っても未知の語での一致は保証されません。上限を大きくすると調べる語が急増するので、[上限と照合の設定](#上限と照合の設定)も確認してください。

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
2. `"ab"` を実際のアルファベットに置き換え、文字を読むたびに更新する成分を数えて `state_bound` を決めます。素数を変えるときは `Field` の定義を変更します。
3. 空文字列や、入力の順番によって答えが変わる語などを `validation_words` に入れます。上限の見積もりと照合結果から、[候補の保証](#候補を採用する前に確認する)を確かめます。

`state_bound` が小さすぎる例も試せます。上の `learn_ab.cpp` で `state_bound` を2にすると、学習時に調べるのは空文字列、`"a"`、`"b"` だけで、答えはすべて0です。照合用の語を省くと常に0を返す候補が得られます。上のコードでは `"aabbb"` の答えが6なので、不一致を検出して `std::domain_error` が出ます。このように、候補の違いが答えに出る語を照合用に入れます。詳しい制約は[線形オートマトンと DP の復元](#線形オートマトンと-dp-の復元)を参照してください。

## 候補を採用する前に確認する

| `Assurance` | 結果の読み方 |
| --- | --- |
| `proven` | API の前提を証明できれば、対象の入力全体に結果を使えます。 |
| `empirically_verified` | 照合した入力で一致しました。境界ケースや別の小入力も愚直解と比較します。 |
| `unverified` | 候補を得た段階です。学習に使っていない入力を用意して照合します。 |
| `probabilistic` | 誤り確率の上界がある方式を表す予約値です。 |

漸化式や疎補間など、戻り値が `std::optional` の機能では `std::nullopt` が候補を採用できなかったことを表します。学習入力と照合入力を見直し、次に探索する範囲を広げます。照会回数や作業領域の上限を超えると例外が出ます。状態数や次数の上限を緩くすると、愚直解の呼び出しが大きく増える機能があります。愚直解には、同じ入力に同じ値を返す関数を使います。

## 線形オートマトンと DP の復元

```text
recover_weighted_automaton<Field>(alphabet, state_bound, oracle, options = {})
    -> WeightedRecovery<Field>
```

文字を1個読むたびに状態ベクトルに対応する行列を掛け、最後に出力ベクトルとの積を取る表現を復元します。この計算を `f(w) = α M(w) η` と書きます。

- `Field` は答えと状態に使う型です。例えば法998244353で数えるなら `PrimeField<998244353>` を使います。
- `alphabet` には使う文字を1バイトずつ重複なく並べます。例えば `"ab"` は `a` と `b` の2文字を許します。
- `state_bound` には全入力の答えを再現できる線形表現の次元の上限を渡します。各文字を読んだ後の更新と最後の答えを、それぞれ線形に計算できる状態を考えて成分を数えます。定数を足す更新に必要な成分 `1` も数えます。3成分で書けるなら上限は3で、より少ない成分で表せる場合は `automaton.state_count()` が3を下回ります。
- `oracle` には `std::string_view` を受け取り `Field` の答えを返す関数を渡します。空文字列にも答えられ、同じ語には常に同じ値を返す必要があります。
- `options` は `WeightedRecoveryOptions` です。省略時は候補を作り、学習中に照会した語との一致を確認します。確認に使う語を追加するには `validation_words` を指定します。

`result.automaton` は初期ベクトル、遷移行列、出力ベクトルを持ち、`evaluate(w)` で語を評価できます。`result.assurance` は保証の範囲、`oracle_calls` は実際に愚直解を呼んだ回数、`maximum_query_length` は照会した最長の語のバイト数です。

### 上限と照合の設定

上限が分かっていて接尾辞を全列挙する場合は `assume_state_bound = true` を指定できます。上限の仮定のもとで、全入力と一致する最小次元の表現を復元し、`assurance` は `proven` になります。

上限を仮置きする場合は既定の `false` を使います。この場合の `empirically_verified` は照会した語で一致したことを表します。アルファベットが空の場合は空文字列だけを扱うので、指定を省略しても `proven` です。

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

## 多項式係数の漸化式

`guess_polynomial_recurrence<Field>(samples, order, degree, options)` は、`Σ p_j(n) a[n+j] = 0` を満たす係数多項式を探します。`search_polynomial_recurrence` は指定した範囲を漸化式の位数、係数多項式の次数の順に試します。`coefficients()[j]` は `p_j` の係数を定数項から並べた列です。`generate` で後続項を生成し、`term` で指定した項を求められます。

- `samples` には `a[0], a[1], ...` を `Field` の値で渡します。`options.holdout_terms` で指定した末尾の項（既定は8項）を照合に使います。
- `order` は何個前までの項を使うかを表す位数で、1以上です。`degree` は各係数 `p_j(n)` の次数上限です。例えば `a[n+2] = a[n+1] + a[n]` なら `order = 2, degree = 0` を指定できます。位数や次数を探す場合は `search_polynomial_recurrence(samples, max_order, max_degree, options)` にそれぞれの上限を渡します。

例えば、フィボナッチ数列の先頭8項から式を推定し、第10項（0始まり）を求めます。末尾の2項は推定した式の照合に使います。

```cpp
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/recurrence.hpp>
#include <array>
#include <iostream>

int main()
{
    namespace synth = sirkit::synthesis;
    using Field = synth::PrimeField<998244353>;
    const std::array<Field, 8> samples{0, 1, 1, 2, 3, 5, 8, 13};
    const auto result = synth::guess_polynomial_recurrence<Field>(
        samples, 2, 0, {.holdout_terms = 2});
    if (!result) return 1;
    const std::array<Field, 2> initial{samples[0], samples[1]};
    std::cout << result->recurrence.term(initial, 10).value() << '\n'; // 55
}
```

リポジトリのルートに `learn_sequence.cpp` として保存します。以降のC++例もファイル名を替えて同じコマンドでビルドできます。

```sh
c++ -std=c++20 -O2 -pthread -I Auto/include -I . learn_sequence.cpp -o learn_sequence
./learn_sequence
```

出力は `55` です。自分の問題では、愚直解から得た連続した項を `samples` に渡します。`term` には先頭の `order` 項と知りたい添字を渡します。

`search_polynomial_recurrence` に `{.search_threads = 4}` を渡すと、同じ位数の複数の次数を並行して調べます。既定値は1です。並行実行でも位数と次数の小さい順に結果を確認し、最初に成立した式を返します。同時に調べる候補の行列の合計を `max_matrix_entries` 以内に収めます。並行実行には、体の演算を複数スレッドで同時に呼べる型が必要です。

既知の各 `n` で式を立てると、未知の多項式係数に関する同次線形方程式が得られます。消去して零空間から候補を取り、全係数に共通する多項式因子を除きます。学習に使わなかった末尾の項で、正規化した式が未知項を予測できるか確認します。有限個の項から将来の挙動までは確定できません。漸化式の位数を `r`、係数多項式の次数を `d`、学習用の式数を `m`、確認用の式数を `h` とします。`W=(r+1)(d+1)` とすると、位数と次数の組を1つ試すのに `O(mW² + hW)` 回の体演算と `O(mW)` の作業領域を使います。

`p_r(n)=0` では式から次の項を割り出せないので、生成時は `RecurrencePole` を送出します。係数が定数の場合は既存の `LinearRecurrenceTerm` を使います。法 998244353 では `polynomial_recurrence_term_fast` で多項式行列の区間積を使えます。最高階の係数を遷移行列の各項に掛けて分母を後からまとめて割り、積が零なら接頭区間を二分探索して最初の極を報告します。 [Kauers・Koutschan の論文](https://www.algebra.uni-linz.ac.at/people/mkauers/publications/kauers22.pdf)・[Bostan・Gaudry・Schost の論文](https://specfun.inria.fr/bostan/publications/BoGaSc07.pdf)・[多項式行列の区間積](../Document/polynomial_matrix_product.md)

## 疎多項式補間

`interpolate_sparse<Field>(degree_bound, term_bound, oracle, options)` は、値を返す関数から単変数多項式の非零項を求めます。各変数の次数上限を配列で渡せば、多変数版を使えます。結果の `terms` には各項の指数と係数が入り、`evaluate` で値を求められます。

- `degree_bound` は許す最大の指数、`term_bound` は係数が0でない項の個数の上限です。例えば `3x^50 + 2` ではそれぞれ `50` と `2` で、定数項も1項に数えます。多変数版の次数上限は各変数の順に並べます。
- `oracle` は単変数版では `Field` を、多変数版では各変数の値を並べた `std::span<const Field>` を受け取り、代入した結果を `Field` で返します。

次の例では `oracle` に任意の `x` で答える関数を渡し、項を復元して `x = 1` で評価します。自分の問題では `oracle` の本体を代入結果の愚直計算に置き換えます。

```cpp
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/sparse_interpolation.hpp>
#include <iostream>

int main()
{
    namespace synth = sirkit::synthesis;
    using Field = synth::PrimeField<998244353>;
    const auto oracle = [](Field x) { return Field{3} * x.pow(50) + Field{2}; };
    const auto result = synth::interpolate_sparse<Field>(
        50, 2, oracle, {.verification_queries = 3});
    if (!result) return 1;
    std::cout << result->terms.size() << ' ' << result->evaluate(Field{1}).value() << '\n'; // 2 5
}
```

多変数の指数を混合基数の整数に写すと、単変数の指数として扱えます。素体の標数を `p` としたとき、`∏(degree_i+1) ≤ p-1` が必要です。この条件で指数が原始根の位数 `p-1` を法として衝突するのを防ぎます。

原始根の等比数列上で評価すると、各単項式はある比を持つ等比数列になります。その和に Berlekamp–Massey 法を適用して比の候補を得ます。比から離散対数で指数を復元し、Vandermonde 系から係数を求めます。2つの候補の差は項数上限 `t` の2倍以下の等比数列の和です。相異なる比に対する Vandermonde 行列は正則なので、先頭の `2t` 評価が一致する候補は同じ多項式です。次数と項数の上限が数学的に分かっている場合に `assume_bounds = true` を指定します。

学習の照会は高々 `2t` 回で、同じ点に戻る場合は値を再利用します。未使用点で確認する場合は `verification_queries` を指定します。多項式の因数分解に加え、符号化後の次数範囲を `D` とすると、指数復元は表を共有した Baby-step Giant-step 法で期待 `O((t+1)√(D+1))` 回の体演算とハッシュ表操作を行います。 [Ben-Or・Tiwari の原論文](https://doi.org/10.1145/62212.62241)・[Massey の原論文](https://www.isiweb.ee.ethz.ch/archive/massey_pub/pdf/BI411.pdf)・[van der Hoeven・Lecerf による有限体上の補間](https://www.texmacs.org/joris/ffsparse/ffsparse.html)

## 有限オートマトン学習

`learn_dfa(alphabet, membership, equivalence, options)` は、真偽を返す愚直解から完全 DFA を学習します。 `equivalence(candidate)` は候補と答えが異なる語を返し、反例がない場合は `std::nullopt` を返します。全入力での等価性を判定できる照会に `exact_equivalence = true` を設定すると、学習結果に最小 DFA の保証が付きます。判定後は `accepts` で語を評価し、`write_dot` で状態遷移を DOT 形式に出力できます。

`alphabet` は使う1バイト文字を重複なく並べた文字列です。`membership` は `std::string_view` を受け取り、受理するなら `true` を返します。空文字列も判定できるようにします。

接頭辞のあとに異なる接尾辞を付け、その真偽の組を表の1行にします。次の1文字を付けても表に同じ行があるよう接頭辞を増やし、今は同じ行でも1文字延ばすと区別できる状態があれば、その違いを表す接尾辞を足します。候補と目標で答えが異なる語が出たときは、その接頭辞を足すことで次の候補に反例を取り込みます。状態数 `n` と最長反例長 `L` に対して、等価性照会の内部コストを除く操作は多項式時間です。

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

状態数上限から必要な長さの語をすべて調べて等価性照会を代替します。2つの DFA の状態を合わせて `N` 個とすると、受理・非受理の分類を遷移先の分類で繰り返し細分できるのは高々 `N-2` 回です。したがって差があれば、長さがこの上限以下の語で見つかります。状態数上限を緩くすると照会数は指数的に増えます。 [Angluin の原論文](https://doi.org/10.1016/0890-5401(87)90052-6)

## 付属デモとテストを実行する

CMake を使う場合は、リポジトリのルートから次を実行します。自分のプロジェクトでは `add_subdirectory` で `Auto/` を追加し、プログラムに `sirkit_auto` をリンクできます。

```sh
cmake -S Auto -B Auto/build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build Auto/build
Auto/build/auto_demo
ctest --test-dir Auto/build --output-on-failure
```

`auto_demo` は部分列の個数、漸化式、疎多項式、DFA を順に試します。`ctest` は単体テスト8件とデモ3件を実行します。`Auto/build/auto_dfa_dot > automaton.dot` で DFA の状態遷移図、`Auto/build/auto_synthesis` で区間集計、窓の更新、貪欲法のデモも確認できます。mainへのプルリクエストでは、GCCとClangでテストと生成ヘッダーの単独ビルドを行います。 [デモのソース](examples/demo.cpp)・[区間・増分・貪欲法の合成](synthesis.md)

## ベンチマーク

`-DSIRKIT_AUTO_BENCHMARKS=ON` を指定してビルドすると、`auto_bench_dfa` と `auto_bench_recovery` を実行できます。後者は線形 DP の照会数、既存の密補間との比較、漸化式の逐次計算と区間積の比較を出力します。

Core i9-14900K の論理 CPU 12 に固定し、GCC 15.2 の Release ビルドで9回測った中央値です。次数8192の2項式では、疎補間が4照会で 0.109 ms、密補間が8,193照会で 6.714 ms でした。次数32では密補間の方が速い結果でした。これらの時間には、疎補間で使う原始根の準備も含まれます。位数・係数次数ともに1の漸化式で第10万項を求めると、逐次計算は 6.406 ms、行列区間積は 0.126 ms でした。

線形 DP の例では状態数上限10から3次元の表現を得るのに4,095回照会しました。長さ19以下をすべて列挙した場合の照会数は1,048,575回です。後者は計算値です。状態数上限だけを使う DFA の例では、上限を2から14に緩めると照会数は7回から32,767回に増えました。

## 関連研究と適用範囲

- 遅延セグメント木へ拡張するには、区間更新を要約に作用させる規則も必要です。 [AutoLifter](https://arxiv.org/abs/2202.12193)・[SyGuS](https://doi.org/10.1109/FMCAD.2013.6679385)
- 組合せ最適化 DP で候補を枝刈りするには、後続の遷移でも保たれる優越関係が必要です。 [MetHyl](https://arxiv.org/abs/2202.12208)
- 木への拡張には、部分木の差を区別するための照会が要ります。min-plus などの半環では、除算を使う行消去を適用できません。
- 式の簡約では、同じ値を表す式を同じグループにまとめる手法があります。簡約の正しさは、使用する書き換え規則が元の式と同じ値を保つことに依存します。 [egg](https://homes.cs.washington.edu/~cnandi/docs/popl21-cr.pdf)

## ライセンス

このフォルダの実装は [CC0-1.0](../LICENSE) です。参考文献の数学的仕様に基づいて実装し、第三者の実装コードは取り込んでいません。線形代数、漸化式、数論、多項式にはリポジトリ内の実装を再利用します。
