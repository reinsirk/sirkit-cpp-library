# 自動DP

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/weighted_automaton.hpp) · [テスト](tests/weighted_automaton.cpp)

短い文字列に対して答えを返す愚直解から、文字列を先頭から1文字ずつ読んで個数や得点を求めるDPを推定します。推定したDPは、単独で動く C++ コードとして出力できます。

関数と型は `sirkit::synthesis` 名前空間にあります。利用するには `#include <sirkit/synthesis/weighted_automaton.hpp>` を追加します。 [オプション](#オプション) · [使用例](#使用例)

## 関数

### recover_weighted_automaton　愚直解からDPを推定する

```text
WeightedRecovery<Field> recover_weighted_automaton<Field>(
    std::string_view alphabet, Oracle&& oracle, WeightedRecoveryOptions options = {})
WeightedRecovery<Field> recover_weighted_automaton<Field>(
    std::string_view alphabet, std::size_t state_bound, Oracle&& oracle,
    WeightedRecoveryOptions options = {})
```

**状態数の上限が分からなければ、`state_bound` は省略できます。** `recover_weighted_automaton<Field>(alphabet, oracle)` と呼ぶと、Auto が上限を1から順に増やし、調べた文字列すべてで愚直解と答えが一致する最初のDPを返します。見つかったDPが使う値の個数は `result.automaton.state_count()` で確認できます。

対象は、文字ごとに決まった行列で状態を更新し、最後に各成分の重み付き和を返すDPです。この表現を重み付きオートマトンと呼びます。

#### 引数

- `Field` は答えと状態に使う型です。例えば998244353で割った余りを求めるなら `sirkit::ModInt998244353` を使います。
- `alphabet` には使う文字を1バイトずつ重複なく並べます。例えば `"ab"` は `a` と `b` の2文字を許します。
- `oracle` には `std::string_view` を受け取り `Field` の答えを返す関数を渡します。空文字列にも答えられ、同じ語には常に同じ値を返す必要があります。
- `state_bound`（省略可）は、1文字読むたびに更新する値の個数の上限です。指定する場合は `alphabet` と `oracle` の間に入れます。定数を足すために使う `1` も1個と数えます。実際に使う値の個数は指定した上限より少ないこともあります。
- `options` は `WeightedRecoveryOptions` です。愚直解に渡す文字列の長さは `max_query_length` で制限できます。学習中に照会した語に加え、`state_bound` を省略すると自動生成した語でも答えを照合します。`validation_words` で照合用の語を追加できます。

#### 戻り値

- `result.automaton` は推定したDPです。同じモデルで何度でも文字列を評価できます。
- `result.assurance` は結果を保証できる範囲です。既定では、調べた文字列で答えが一致したことを示します。 [上限と照合の設定](#上限と照合の設定)
- `result.oracle_calls` は愚直解を呼んだ回数、`result.maximum_query_length` は渡した文字列の最大バイト数です。

#### 計算量

文字の種類を `k`、復元した成分数を `r`、上限を `D` とします。既定の方法では長さ `D-1` 以下の文字列をすべて接尾辞に使います。その個数を `K` とすると、上限を固定した1回の基底構築で愚直解を呼ぶ回数は高々 `(1+kr)K` 回です。自動探索では上限を順に増やします。 [復元の仕組みと計算量](#復元の仕組みと計算量)

### evaluate　文字列の答えを求める

```text
Field WeightedAutomaton<Field>::evaluate(std::string_view word) const
```

`result.automaton.evaluate(word)` は推定したDPで答えを計算します。`word` に `alphabet` にない文字が含まれると `std::invalid_argument` が出ます。長さ L の文字列に対して時間は `O((1+L)(1+r²))`、追加領域は `O(1+r)` です。

### state_count など　モデルの中身を調べる

```text
std::size_t state_count() const noexcept
std::string_view alphabet() const noexcept
std::span<const Field> initial() const noexcept
std::span<const Field> final() const noexcept
std::span<const Matrix<Field>> transitions() const noexcept
```

`state_count()` は状態の成分数、`alphabet()` は文字の一覧を返します。`initial()` は初期値、`final()` は答えを求める重み、`transitions()` は文字の一覧と同じ順に並ぶ遷移行列を返します。いずれも O(1) です。返されたビューは元のモデルが保持するデータを参照します。

### emit_weighted_automaton_cpp　評価関数を生成する

```text
std::string emit_weighted_automaton_cpp(const WeightedAutomaton<Field>& model)
```

`emit_weighted_automaton_cpp(model)` は `sirkit_synthesized::weighted_evaluate(word)` を定義する文字列を返します。整数版は同じ幅の符号付き整数、剰余版は `std::uint32_t` を返し、どちらも標準 C++ だけで動きます。分数版は `sirkit::Fraction` を返すので、コンパイル時は `Math/Fraction.cpp` を参照できるようにします。

### serialize_weighted_automaton　モデルを文字列に保存する

```text
std::string serialize_weighted_automaton(const WeightedAutomaton<Field>& model)
```

係数の種類、文字の一覧、初期値、出力の重み、遷移行列を保存します。

### deserialize_weighted_automaton　モデルを読み込む

```text
WeightedAutomaton<Field> deserialize_weighted_automaton<Field>(
    std::string_view text, std::size_t max_elements = 4'000'000)
```

`deserialize_weighted_automaton<Field>(text)` の `Field` には保存時と同じ型を指定します。法が同じなら、Sirkit と AtCoder Library（ACL）の modint は互いのモデルを読み込めます。従来の `deserialize_weighted_automaton<998244353>(text)` も使えます。整数の幅や法が違うと `std::invalid_argument`、係数の総数が上限を超えると `std::length_error` が出ます。

モデルの保存・読み込み・評価関数の生成には、それぞれ `O(1+k+r+kr²)` の時間と領域を使います。モデルを保存するときは、復元に使った前提や保証も別途記録してください。

## 型と設定

### Field はどの型を使えばよいか

`recover_weighted_automaton` と `evaluate` には、次の型が使えます。愚直解の戻り値も同じ型にします。

| 用途 | `Field` に指定する型 | 評価結果 `x` の取り出し方 |
| --- | --- | --- |
| 法を取らずに整数で計算する | `std::int64_t` | `x` をそのまま使う |
| 998244353で割った余りを求める | `sirkit::ModInt998244353` または `atcoder::modint998244353` | `x.val()` |
| 1000000007で割った余りを求める | `sirkit::ModInt1000000007` または `atcoder::modint1000000007` | `x.val()` |
| 有理数で厳密に計算する | `sirkit::Fraction` | `x.numerator()` と `x.denominator()` |

別の素数 `P` を法にする場合は `sirkit::StaticModInt<P>` を使います。復元中に逆元を使うので、法には素数を指定してください。実行時に法を設定する型では、モデルを使い終わるまで法を変えないでください。

後述の `learn_ab.cpp` を ACL で試すには、`#include <atcoder/modint>` を追加して `using Field = atcoder::modint998244353;` に変更します。このリポジトリに同梱した ACL を使う場合は `#include <atcoder/modint.hpp>` と書き、コンパイル時に `-I Verify/current/vendor` を追加してください。

従来の `sirkit::synthesis::PrimeField<P>` と `x.value()` も引き続き使えます。どの型でもモデルを保存し、読み込んでから C++ ヘッダーを生成できます。

整数を指定すると、Auto は途中の割り算を `sirkit::Fraction` で行い、最後に状態を取り直して係数を整数にします。例えば、初期値が2で `a` のたびに2を足し、`b` のたびに3を引く得点は常に整数です。ところが `a` による変化を1単位とすると、`b` の変化は −3/2 単位になります。そこで1点を1単位として表せるように基底を変えます。

整数版では愚直解の戻り値とモデルの係数、評価中の各積と和が指定した整数型に収まる必要があります。復元中の分数や `sirkit::Fraction` 版では、各演算の既約分数の分子と分母が `int64_t` に収まる必要があります。範囲を超えると `std::overflow_error`、整数で表せない出力を検出すると `std::domain_error` が出ます。愚直解の中のオーバーフローは呼び出し側で防いでください。

## オプション

[初回設定](README.md#cmake-の初回設定)を済ませたら、`Auto/work/weighted_automaton/` で `cmake --build build` を実行します。提出用の `build/weighted_automaton_submit.cpp` には、評価関数、解答用の `main`、生成記録が入ります。設定を編集した後も同じコマンドで、提出用ファイル、生成ヘッダー `build/weighted_automaton.hpp`、実行ファイル `build/weighted_automaton` を作り直せます。[機能ごとのビルド手順](README.md#機能のフォルダからビルドする)

**テンプレートでは `state_bound` を省略しています。** [生成プログラム](template/weighted_automaton/weighted_automaton_generate.cpp)の作業用コピー `Auto/work/weighted_automaton/weighted_automaton_generate.cpp` で、まず次の4か所を問題に合わせてください。

- `Field` は答えを計算する型です。例では `atcoder::modint998244353` で、998244353 で割った余りを求めます。
- `alphabet` は入力に現れる文字を重複なく並べた文字列です。例の `"ab"` は `a` と `b` の2種類です。
- `brute` は短い文字列を受け取り、答えを `Field` で返します。例では部分列 `ab` の個数を数えます。空文字列の答えも必要です。
- `max_length` は愚直解に渡せる最大バイト数です。例では8を `max_query_length` に渡します。DPの成分数を制限する `state_bound` とは独立に決められます。

### 設定を渡す

例えば、部分列 `ab` を数える例に検算用の入力を追加するには、`main` の `const auto result = ...;` を次のコードに置き換えます。指定しなかった項目には `WeightedRecoveryOptions` の既定値が使われます。

```cpp
const std::string_view checks[] = {"aabbb", "bbbaaa"};
synth::WeightedRecoveryOptions options;
options.max_query_length = max_length;
options.validation_words = checks;
const auto result = synth::recover_weighted_automaton<Field>(
    alphabet, brute, options);
```

`"aabbb"` の答えは6、`"bbbaaa"` は0です。自動探索では、検算で不一致が見つかると成分数の上限を増やして再試行します。検算を通っても、未知の入力に対して正しいとは限りません。

### 愚直解に渡す文字列の長さ

#### `max_query_length`　1語の長さ（既定は制限なし）


API の既定値は `std::numeric_limits<std::size_t>::max()` です。0を指定すると空文字列だけを許します。`state_bound` を指定した場合も有効です。推定後の `evaluate` にはこの制限はありません。

Auto は上限以内の文字列だけを照合用に生成します。学習にもっと長い文字列が必要になった場合や、`validation_words` に上限を超える文字列を指定した場合は、その文字列を愚直解に渡す前に `std::length_error` が出ます。

### `validation_words`　追加で検算する文字列（既定は空）

答えが変わる境界や、間違いやすい入力を指定します。`alphabet` にない文字を含むと `std::invalid_argument` になります。文字列と `std::string_view` の配列は、推定が終わるまで保持してください。

### `max_oracle_calls`　愚直解を呼ぶ回数（既定値 1,000,000）

推定と検算の合計です。自動探索では上限を変えて再試行した分も含みます。同じ文字列の答えは再利用します。実際の回数は `result.oracle_calls` で確認できます。

### `max_suffixes`　調べる接尾辞の個数（既定値 100,000）

接頭辞の後ろに付けて状態を区別する文字列を、空文字列も含めて数えます。上限を `D`（1以上）とすると、通常は長さ `D-1` 以下の接尾辞をすべて調べます。`"ab"` では上限3で7個、上限4で15個になります。

### `max_word_bytes`　保存する文字列の合計（既定値 16,000,000 バイト）

接頭辞、接尾辞、問い合わせの記録、自動で用意した検算用の文字列などの長さを数えます。文字列を管理するデータ構造や行列のメモリは含みません。

### `max_matrix_elements`　表や行列の要素数（既定値 4,000,000）

状態の違いを調べる表や、文字ごとの更新行列を作る際の上限です。単位は要素数です。例えば同じ要素数でも、分数と剰余では必要なメモリが異なります。

### `oracle_threads`　愚直解の並列実行数（既定値 1）

1なら逐次実行し、0は `std::invalid_argument` になります。例えば `options.oracle_threads = 4;` とすると、観測行列を1行作るたびに、まだ答えを求めていない文字列の `brute` を最大4スレッドで実行します。独立な行の選択、逆行列の計算、遷移行列を求める行列積は逐次実行します。愚直解の計算が重く、複数の入力を同時に処理しても安全な場合に増やしてください。

### `assume_state_bound`　成分数の上限を保証するか（既定値 `false`）

`state_bound` を明示し、その個数で全入力を処理できると証明できた場合だけ `true` にします。上限を試しに指定するときは `false` のままにします。[保証の違い](#上限と照合の設定)も参照してください。

### `random_suffix_trials`　接尾辞の抽出を試す回数（既定値 0）

0なら全列挙します。正の値を指定すると、接尾辞をランダムに抽出します。重複があるため、指定回数と得られる個数は一致しない場合があります。`state_bound` の省略時や `assume_state_bound = true` との併用時は、正の値を指定できません。

### `seed`　乱数の種（既定値 0）

自動探索の検算用の文字列と、ランダムに抽出する接尾辞に使います。同じ環境で同じ試行を再現するときは固定し、別の入力でも試したいときは変えてください。

### 上限に達したとき

`std::length_error` が出たら、エラー文に対応する設定を確認します。

- `max_query_length` は1語の長さ、`oracle call budget` は `max_oracle_calls`、`storage budget` は `max_word_bytes` を確認します。
- `suffix budget` は `max_suffixes`、`max_oracle_calls`、`max_matrix_elements` のうち最も小さい値を確認します。
- `row-basis budget` や `transition matrix budget` は `max_matrix_elements` を確認します。成分数の上限を大きめに指定した場合は、必要な個数も見直してください。

### 上限と照合の設定

**自動探索で得た成分数は、すべての入力でその個数が足りるという保証にはなりません。** 例えば、長さ13で初めて答えが1になる関数は、長さ12までしか試さないと常に0を返す関数と区別できません。違いが出る入力を知っている場合は `validation_words` に追加できます。[照合用の文字列を追加する例](#自動探索に照合用の文字列を追加する)

`state_bound` を省略すると、Auto は推定中に使う文字列に加えて、次の文字列でも答えを照合します。自動生成する文字列は `max_query_length` の範囲に限ります。

- 空文字列を調べ、長さ1以上を許す場合は各1文字も調べます。さらに文字集合の順に短い語から、長さ4以下、空文字列と各1文字を含めて計128語に達するまで追加します。
- 文字集合が空でなければ長さ5〜12のうち、許される長さごとに4個ずつランダムに生成します。既定では計32個、`max_query_length = 8` なら長さ5〜8の計16個です。乱数の種は `options.seed`（既定は0）です。長さを制限しなければ、学習では長さ13以上の語を問い合わせる場合もあります。
- `validation_words` を指定すると自動生成分に追加されます。どの試行でも同じ語への問い合わせは再利用し、`max_oracle_calls` は全試行の合計に適用します。予算を超えると `std::length_error` になります。

文字集合が空の場合を除き、自動探索の結果は `Assurance::empirically_verified` です。未知の語での一致や真の最小次元を保証しません。自動探索で `assume_state_bound = true` や正の `random_suffix_trials` を指定すると `std::invalid_argument` になります。

`state_bound` を仮に決めて試す場合は、`assume_state_bound` を既定値の `false` にして、違いが表れそうな入力を `validation_words` に追加します。`Assurance::empirically_verified` は、調べた範囲で愚直解と答えが一致したことを表します。

上限が正しいと証明できた場合は `assume_state_bound = true` を指定できます。Auto は呼び出し側が示した上限を前提にします。既定の方法で短い接尾辞をすべて調べると、その前提のもとで全入力に対して正しい最小次元のモデルが得られ、`result.assurance` は `Assurance::proven` になります。Auto 自身が上限の正しさを検証するわけではありません。文字集合が空の場合は空文字列だけを調べればよいので、指定を省略しても `proven` です。

観測できた独立な状態が上限を超えた場合や、照会した答えとモデルが食い違った場合は `std::domain_error` が出ます。上限が小さいと、照会した語だけで一致する候補が返ることもあります。上限0で返せるのは、常に0を返すモデルだけです。

## 使用例

### AtCoder ABC104 D - We Love ABC

`A`、`B`、`C`、`?` からなる長さ10万以下の文字列が与えられます。それぞれの `?` を独立に `A`、`B`、`C` のどれかに置き換えます。すべての置き換え方について、左から順に `A`、`B`、`C` を選ぶ方法を合計し、1,000,000,007 で割った余りを求めます。3文字は離れていてもかまいません。 [ABC104 D - We Love ABC](https://atcoder.jp/contests/abc104/tasks/abc104_d?lang=ja)

まず `A?BC` で考えます。`?` を1文字変えるだけでも、同じ文字列から複数の組を選べます。

| 置き換えた文字列 | 選び方 | 個数 |
| --- | --- | ---: |
| `AABC` | 先頭と2番目のどちらの `A` も使える | 2 |
| `ABBC` | 2番目と3番目のどちらの `B` も使える | 2 |
| `ACBC` | `B` より後ろの `C` だけが使える | 1 |

答えは合計5です。

#### 1. 小さい入力を解く関数を書く

最初の `?` を3通りに置き換え、それぞれを再帰的に解きます。`?` がなくなったら3か所の選び方を全探索します。長さを N、`?` の個数を Q とすると、時間は O(3^Q × N³) かかります。

```cpp
namespace synth = sirkit::synthesis;
using Field = sirkit::ModInt1000000007;

Field brute(std::string_view input)
{
    std::string s(input);
    const auto pos = s.find('?');
    Field answer = 0;
    if (pos != std::string::npos) {
        for (char c : std::string_view("ABC")) {
            s[pos] = c;
            answer += brute(s);
        }
        return answer;
    }
    for (std::size_t i = 0; i < s.size(); ++i)
        for (std::size_t j = i + 1; j < s.size(); ++j)
            for (std::size_t k = j + 1; k < s.size(); ++k)
                if (s[i] == 'A' && s[j] == 'B' && s[k] == 'C') answer += 1;
    return answer;
}
```

Auto は空文字列や `"AB"` にも答えを求めます。問題の制約では長さ3以上ですが、この関数なら3か所を選べないときも自然に0を返せます。

#### 2. Auto に愚直解を渡す

```cpp
const auto result = synth::recover_weighted_automaton<Field>("ABC?", brute);
const auto &model = result.automaton;
std::cout << model.evaluate("A?BC").val() << '\n';  // 5
```

`"ABC?"` は入力に現れる文字の一覧です。置き換え前の文字列を解くので、`?` も含めます。第2引数には関数 `brute` をそのまま渡します。どの短い文字列で関数を呼ぶかは Auto が決めます。

戻り値の `automaton` が、1文字読むごとにいくつかの値を更新して答えを求める計算方法です。このように、文字ごとに決まった行列で値を更新し、最後に値の重み付き和を返す仕組みを**重み付きオートマトン**と呼びます。

#### 3. 評価関数を生成して解答の main から呼び出す

[生成用プログラム](examples/abc104_d.cpp) は愚直解からモデルを復元し、次の1行で評価関数を標準出力に書き出します。

```cpp
std::cout << synth::emit_weighted_automaton_cpp(model);
```

CMake がこの出力を `Auto/build/abc104_d_generated/generated.hpp` に保存します。[解答用の main](examples/abc104_d_main.cpp) は `#include "generated.hpp"` でヘッダーを読み込み、`sirkit_synthesized::weighted_evaluate(s)` で答えを求めます。リポジトリのルートで実行してください。

```sh
cmake -S Auto -B Auto/build -DCMAKE_BUILD_TYPE=Release
cmake --build Auto/build --target abc104_d
printf 'A?BC\n' | Auto/build/abc104_d
printf 'A??C\n' | Auto/build/abc104_d
```

手元では生成時に `4 states, 1140 queries, max length 12` と表示されました。Auto は長さ12以下の文字列で愚直解を1,140回呼び、4個の値を更新する計算方法を見つけました。

順に `5` と `8` が出ます。2つ目は公式の入力例1です。解答プログラムは各文字で4行4列の行列を使って値を更新するので、長さ N に対して O(N) 時間です。入力が変わっても推定をやり直す必要はありません。

**提出するのは `Auto/build/abc104_d_submit.cpp` です。** ビルド時に `abc104_d_main.cpp` の `#include "generated.hpp"` が生成ヘッダーの内容に置き換わります。愚直解や再生成コマンドもコメントで残ります。

別の問題に応用するときは、[初回設定](README.md#cmake-の初回設定)の後に `Auto/work/weighted_automaton/` を開きます。`weighted_automaton_generate.cpp` で文字集合、愚直解に渡す長さの上限、愚直解を変更し、`weighted_automaton_solution.cpp` に入出力を書きます。生成した評価関数の前後にコードを加えるときは、[weighted_automaton.hpp.in](template/weighted_automaton/weighted_automaton.hpp.in) の作業用コピーを編集します。`@BODY@` の位置に `emit_weighted_automaton_cpp` の戻り値が入ります。

#### 4. 長い入力にも使えると確かめる

自動探索で分かるのは、調べた入力で答えが一致したことまでです。ここで初めて、4個の値で足りる理由を考えます。

途中まで読んだ文字列について、置き換え方の総数を W、各置き換え方で作れる `A`、`AB`、`ABC` の個数をそれぞれ合計した値を X、Y、Z とします。最初は (1, 0, 0, 0) です。

- `A` なら、それぞれの置き換え方で新しい `A` が1個増えるので、X に W を足します。
- `B` なら、それまでの各 `A` と組にできるので、Y に X を足します。
- `C` なら、それまでの各 `AB` を完成させられるので、Z に Y を足します。
- `?` なら、上の3通りの更新結果を足します。更新前の値を使うと (3W, 3X + W, 3Y + X, 3Z + Y) です。

最後に Z を返せばよく、すべての更新が定数倍と足し算で書けます。これで4成分あれば足りると分かりました。生成用プログラムの呼び出しを次のように変更し、手順3を再実行すれば、この上限を前提にすべての入力で正しいモデルを復元できます。

```cpp
const auto result = synth::recover_weighted_automaton<Field>(
    "ABC?", 4, brute, {.assume_state_bound = true});
```

`assume_state_bound` は呼び出し側が上限を保証する指定です。推定結果に4と表示されたことだけでは、この保証はできません。

### 部分列 ab を数えるヘッダーを生成する

例として、`a` が先、`b` が後になるように2つの位置を選ぶ方法を数えます。`aabbb` では前の2個の `a` と後ろの3個の `b` を組み合わせるので、答えは6通りです。C++20に対応したコンパイラを用意し、以下は `Auto/` があるリポジトリのルートで実行します。

#### 1. 愚直解と引数を用意する

ここでは 998244353 で割った余りを求めるため、`Field` に `sirkit::ModInt998244353` を指定します。上限が分からない場合は、文字集合と愚直解だけで始められます。

```cpp
namespace synth = sirkit::synthesis;
using Field = sirkit::ModInt998244353;

// brute は位置の組を全探索して答えを返す関数。実装は手順2にあります。
auto result = synth::recover_weighted_automaton<Field>("ab", brute);
auto answer = result.automaton.evaluate("aabbb").val();  // 6
```

#### 自分の問題で上限を決めるには

途中まで読んだ時点で覚えておく値を書き出します。各文字を読んだ後の値と最後の答えが、覚えた値に定数を掛けて足すだけで求まるか確かめます。定数を足すために使う `1` も1成分です。

この問題なら `A` をこれまでの `a` の個数、`P` をこれまでに作れた `ab` の組数とします。初期値は `(1, 0, 0)` です。

| 読む文字 | 更新後の3成分 | 理由 |
| --- | --- | --- |
| `a` | `(1, A + 1, P)` | 将来の組の先頭に使える位置が1つ増える。 |
| `b` | `(1, A, P + A)` | これまでの各 `a` と今の `b` を組にできる。 |

最後に `P` を返せばよいので上限は3です。同じ文字集合でも、単に `a` の個数を求めるなら `(1, A)` の2成分で足ります。これらの更新式を Auto に渡す必要はありません。下の `brute` は位置の組を全探索します。

上限を省略すると、この例では上限1と2で常に0を返す候補ができます。照合用の `"ab"` の答えは1なので、上限3まで進みます。

#### 2. 候補を復元してヘッダーに出力する

次のコードを `learn_ab.cpp` に保存します。第3引数には関数そのものを渡します。例えば Auto が `brute("ab")` を呼ぶと1、`brute("ba")` や `brute("")` を呼ぶと0が返ります。第4引数で `"aabbb"` と `"baabbab"` も照合します。

```cpp
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/weighted_automaton.hpp>

#include <array>
#include <cstddef>
#include <iostream>
#include <string_view>

namespace synth = sirkit::synthesis;
using Field = sirkit::ModInt998244353;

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
    std::cerr << model.evaluate("aabbb").val()
              << " (" << model.state_count() << " states)\n";
    std::cout << synth::emit_weighted_automaton_cpp(model);
}
```

```sh
c++ -std=c++20 -O2 -pthread -I Auto/include -I . learn_ab.cpp -o learn_ab
./learn_ab > weighted_evaluate.hpp
```

照合が通ると端末に `6 (3 states)` と表示され、`weighted_evaluate.hpp` ができます。表示の6は `"aabbb"` での評価値、3は復元したモデルが使う成分数です。`model.evaluate(word).val()` で別の語も試せます。

#### 3. 生成した関数で入力を解く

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

出力は `6` です。評価関数には指定したアルファベットだけからなる語を渡します。戻り値は指定した素数を法とした値です。この例のように CMake を使わず手動でコンパイルする場合は、提出前に `#include "weighted_evaluate.hpp"` の行をヘッダーの中身に置き換えます。生成した関数は標準C++のヘッダーだけでビルドできます。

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

`state_bound` が小さすぎる例も試せます。上の `learn_ab.cpp` で `state_bound` を2にすると、学習時に調べるのは空文字列、`"a"`、`"b"` だけで、答えはすべて0です。照合用の語を省くと常に0を返す候補が得られます。上のコードでは `"aabbb"` の答えが6なので、不一致を検出して `std::domain_error` が出ます。このように、候補の違いが答えに出る語を照合用に入れます。詳しい制約は[上限と照合の設定](#上限と照合の設定)を参照してください。

### 自動探索に照合用の文字列を追加する

例えば長さ13で初めて1になる関数は、短い語だけでは常に0を返す関数と区別できません。違いが表れる入力を追加できます。

```cpp
namespace synth = sirkit::synthesis;
using Field = sirkit::ModInt998244353;
constexpr std::array<std::string_view, 1> extra{"aaaaaaaaaaaaa"};
auto threshold = [](std::string_view w) { return Field(w.size() >= 13); };
auto inferred = synth::recover_weighted_automaton<Field>(
    "a", threshold, {.validation_words = extra});
```

## 復元の仕組みと計算量

接頭辞を `u`、接尾辞を `v` とする Hankel 行列の要素 `H[u,v]` に `f(uv)` を置きます。目標の状態次元が高々 `D` なら、長さ `D-1` 以下の接尾辞で到達状態を観測する成分を張れます。長さを1ずつ増やすと観測部分空間も広がり、新しい方向が増えなかった時点で文字による遷移を追加しても広がりません。

そこで各接頭辞を、短い接尾辞すべてに対する値の列で表します。既知の行の一次結合になる接頭辞については、その先の遷移も一次結合で得られるので探索を打ち切れます。独立な行だけを伸ばし、文字を1個加えた結果を基底に戻す線形方程式から遷移行列を求めます。Hankel 行列の階数が表現の最小次元になるため、仮定を満たせば `assume_state_bound = true` で求めた状態数は最小です。

アルファベットの大きさを `k`、復元次元を `r`、長さ `D-1` 以下の接尾辞の個数を `K` とします。基底構築で照会する語は追加の確認用入力を除き高々 `(1+kr)K` 個です。同じ語の値は再利用します。行の消去と遷移の構成には `O((1+kr)K(1+r) + (k+1)r³)` 回の体演算を使います。密行列による1語の評価は語長 `L` に対して `O((1+L)(1+r²))` 時間です。

復元後は照会済みの語をすべて照合します。語が多く、接頭辞ごとの状態を保存できる場合は、語を辞書順に並べて共通接頭辞までの状態を使い回します。語数を `q`、総バイト数を `b`、異なる空でない接頭辞の個数を `u` とすると、辞書順の整列と照合に `O(q+b+ur²+qr)` 時間かかります。接頭辞ごとの状態が領域上限に収まらない場合や語が少ない場合は、2本の作業用ベクトルで語を順に照合します。 [文字列の基数ソート](../String/String_Radix_Order.cpp)

ある1語 `w` だけで 1 を返す関数は次元 `|w|+1` の表現を持ちます。値の照会だけで零関数かどうかを判定する決定的な手順は、長さ `D-1` 以下の語をすべて照会する必要があります。未照会の語が1つでも残ると、その語でだけ値が 1 の関数を区別できないからです。したがって最悪でも `K` 回の照会が必要です。

整数版では有理数上での復元後に、分数を含む遷移の行を基底の整数結合で表せるようにします。整数部分を除いた行を互除法で1成分にまとめ、その成分の分母で対応する基底ベクトルを割ります。これに合わせて初期値、出力、全遷移を変換するので、各語の答えは変わりません。1回の基底の加減算または拡大には `O(1+(k+1)r)` 回の演算が別途必要です。

[maspy による解説](https://maspypy.com/ecottea_dp_estimate_method)・[Beimel ほかの論文](https://doi.org/10.1145/337244.337257)・[Worrell の解説](https://www.cs.ox.ac.uk/james.worrell/MA-learning.pdf)
