# Auto の使い方

Auto は小さい入力の答えから、同じ答えを出す計算方法を探す C++20 のライブラリです。例えば文字列の答えは、少数の値を更新する DP で計算できることがあります。数列なら先頭の項から漸化式を探せます。

## クローン後に自動DPを試す

CMake 3.16 以上と C++20 対応のコンパイラ、Make などのビルドツールを用意します。9種類のテンプレートは同梱の AtCoder Library（ACL）で動くので、ACL を別途インストールする必要はありません。

リポジトリのルートで初回設定を済ませると、全9機能の `Auto/work/<機能名>/build/` ができます。以下は Bash の例です。

```sh
cmake -S Auto/template -B Auto/work/.cmake -DCMAKE_BUILD_TYPE=Release
cd Auto/work/weighted_automaton
cmake --build build
printf 'aabbb\n' | ./build/weighted_automaton
```

`6` が出れば成功です。**提出するファイルは `build/weighted_automaton_submit.cpp` です。** ヘッダーの内容はすでに入っています。生成ヘッダーは `build/weighted_automaton.hpp`、実行ファイルは `build/weighted_automaton` です。

次からは作業中の機能のフォルダで `cmake --build build` を実行します。機能を切り替えても初回設定は不要です。

提出用ファイルには生成記録も残ります。実際にビルドした `*_generate.cpp` の全文が行コメントで入ります。愚直解や設定値に加え、自分で書いたコメントも提出先に公開されるので、提出前に内容を確認してください。

ひな形 `.hpp.in` は GitHub の原本へのリンクで参照できます。ヘッダーには両ファイルのパスと SHA-256、再生成コマンドも残ります。ひな形を編集した場合は、再生成に使えるように手元のファイルも保存してください。

[編集するファイル](#どのファイルを編集するか) · [作業用ファイルを初期化する](#作業用ファイルを初期化する) · [機能別の入出力例](#機能を選んでビルドする) · [外部の ACL を指定する](#cmake-の初回設定)

## ツール別マニュアル

| やりたいこと | 用意するもの | マニュアル |
| --- | --- | --- |
| 文字列から個数や得点を計算する | 文字集合、短い文字列の答えを返す関数、状態の成分数の上限（省略時は自動探索） | [自動DP](weighted_automaton.md) · [設定](weighted_automaton.md#オプション) |
| 整数配列から個数や総和を求める | 短い配列の愚直解。値の候補を列挙するか、更新式の次数を自動推定 | [配列の自動DP](array_dp.md) · [設定](array_dp.md#オプション) |
| 文字列が条件を満たすか判定する | 文字集合、真偽を返す関数、状態数の上限または反例を探す関数 | [有限オートマトン（DFA）](dfa.md) · [設定](dfa.md#dfalearningoptions) |
| 数列の続きを求める | 先頭から連続した項、位数と次数の探索範囲 | [多項式係数の漸化式](recurrence.md) · [設定](recurrence.md#オプション) |
| 多項式の非零項を求める | 次数と項数の上限、代入結果を返す関数 | [疎多項式補間](sparse_interpolation.md) · [設定](sparse_interpolation.md#オプション) |
| 隣り合う区間の集計結果をまとめる | 配列の例と、区間の答えを返す関数 | [区間モノイド](monoid.md) · [設定](monoid.md#オプション) |
| 先頭の削除や末尾への追加のたびに集計する | 長さの異なる窓の例と、窓の答えを返す関数 | [窓の増分処理](incremental.md) · [設定](incremental.md#オプション) |
| 目的値を最適にする並べ方を探す | 要素のペア、小さな要素列、順序を採点する関数 | [貪欲な整列規則](greedy.md) · [設定](greedy.md#オプション) |
| 独立した入力の答えを並列に求める | 入力の一覧、1件の答えを返す関数 | [オラクルの並列評価](oracle_batch.md) · [設定](oracle_batch.md#オプション) |

**`state_bound` を省略できるかは、使う機能によって異なります。**

- [自動DP](weighted_automaton.md#オプション)のテンプレートは省略したまま動きます。必要な成分数を自動で探し、調べた入力の範囲で答えを照合します。
- [DFA](dfa.md#テンプレートの設定)のテンプレートは状態数の上限を指定します。省略したい場合は、[反例を探す関数を渡す方法](dfa.md#反例を探す関数を渡す)を使います。

区間・窓・整列のどれを使うか迷ったら、[3つのデモの比較](synthesis.md)も参照してください。

## テンプレートから解答を作る

### どのファイルを編集するか

**`Auto/work/<機能名>/` を編集します。** 例えば二進文字列に `101` が含まれるかを判定する DFA では、`Auto/work/dfa/` の次のファイルを使います。リンク先は原本です。

- [dfa_generate.cpp](template/dfa/dfa_generate.cpp) で文字集合 `alphabet`、状態数の上限 `state_bound`、文字列長の上限 `max_length`、判定関数 `brute` を設定します。探す文字列を `010` に変えるには、`brute` の `"101"` を `"010"` に変えます。
- [dfa.hpp.in](template/dfa/dfa.hpp.in) は出力するヘッダーのひな形です。生成する関数にコメントを付けたいときは、ここに書きます。判定条件だけを変える場合は編集不要です。
- [dfa_solution.cpp](template/dfa/dfa_solution.cpp) に問題の入出力を書きます。答えを `1` / `0` から `Yes` / `No` に変えるときは、このファイルを編集します。

[DFA の設定例と上限の決め方](dfa.md) · [全5項目の既定値とエラーの読み方](dfa.md#dfalearningoptions)

`max_length` には、学習と検証で `brute` に渡せる文字列の最大バイト数を指定します。`101` を探す例では、空文字列から6文字までを使います。上限を超える問い合わせが必要になると、生成を中止します。生成後の `accepts` には6文字を超える入力も渡せます。

ビルド時に CMake が `dfa_generate.cpp` のプログラムを実行します。生成用プログラムは `brute` の答えから状態遷移を求め、ひな形の `@TRANSITIONS@` に遷移表を埋め込みます。CMake はその出力を `dfa.hpp` に保存します。解答用の `main` はこのヘッダーの `accepts` を呼びます。

生成用と解答用の両方の `.cpp` に `using namespace std;` があるので、`vector` や `cout` をそのまま書けます。`<bits/stdc++.h>` を使えない環境では、`#else` 側にある標準ヘッダーを読み込みます。新しく使う機能に必要なヘッダーもそこに追加してください。

#### 提出するファイル

通常のビルドで `build/<機能名>_submit.cpp` ができます。例えば DFA なら、`dfa_solution.cpp` の `#include "dfa.hpp"` を生成ヘッダーの内容に置き換えた `build/dfa_submit.cpp` を提出します。修正するときは作業用ファイルを編集して再ビルドしてください。`build/` 内のファイルへの変更は再生成時に消えます。

9種類のテンプレートのうち、`incremental` だけは提出先でも ACL の `<atcoder/modint.hpp>` が必要です。

#### 作業用ファイルの作成と更新

[初回設定](#cmake-の初回設定)を再実行しても、編集済みのファイルは上書きされません。CMake は各フォルダに `CMakeLists.txt`、2つの `.cpp`、`.hpp.in` のうち足りないファイルだけをコピーします。`Auto/work/` は Git の追跡対象外です。**自分の編集内容は Git から復元できない**ため、残したい解答は別の場所にも保存してください。

以前の `*_generate.cpp` にヘッダーの出力処理を直接書いていた場合は、初回設定で `.hpp.in` を追加しても、生成用プログラムはそのままです。`Auto/template/<機能名>/` の原本と見比べて、ひな形を読み込む処理を作業用の `*_generate.cpp` に取り込んでください。

### 作業用ファイルを初期化する

**初期化すると、対象の4ファイルの編集内容は失われます。バックアップは作りません。** 残したい変更は先に保存してください。

`Auto/work/<機能名>/` で次のコマンドを実行すると、その機能の `CMakeLists.txt`、`*_generate.cpp`、`*_solution.cpp`、`*.hpp.in` が原本に戻ります。自分で追加したファイルや `build/` 内の設定は残ります。

```sh
cmake --build build --target reset_work
cmake --build build
```

提出用ファイルと実行ファイルは、2行目の再ビルドで更新されます。

リポジトリのルートからも初期化できます。`reset_<機能名>` は指定した機能だけに、`reset_work` は全9機能に適用されます。

| 初期化する範囲 | リポジトリのルートで実行するコマンド |
| --- | --- |
| 自動DPだけ | `cmake --build Auto/work/.cmake --target reset_weighted_automaton` |
| 全9機能 | `cmake --build Auto/work/.cmake --target reset_work` |

### CMake の初回設定

リポジトリのルートで次のコマンドを実行します。冒頭の手順で設定を済ませた場合は、[各機能のビルド手順](#機能のフォルダからビルドする)に進んでください。

```sh
cmake -S Auto/template -B Auto/work/.cmake -DCMAKE_BUILD_TYPE=Release
```

`Auto/template/` に原本があり、設定と作業用ファイルは `Auto/work/` にまとまります。例えば自動DPでは次の配置になります。

```text
Auto/work/
├── .cmake/                   共通の CMake 設定
├── weighted_automaton/
│   ├── CMakeLists.txt
│   ├── weighted_automaton_generate.cpp
│   ├── weighted_automaton.hpp.in
│   ├── weighted_automaton_solution.cpp
│   └── build/                機能別の設定、生成ヘッダー、提出用ファイル、実行ファイル
└── dfa/                      ほかの機能も同じ配置
    └── build/
```

既定では全機能が[同梱版の ACL](../Verify/current/vendor/atcoder/) を使います。**外部の ACL を使う場合だけ**、`atcoder/modint.hpp` が入っているフォルダを `ACL_ROOT` に指定します。初回設定と同じコマンドに次のように追加します。初回設定時は環境変数 `ACL_ROOT` でも指定できます。

```sh
cmake -S Auto/template -B Auto/work/.cmake -DCMAKE_BUILD_TYPE=Release -DACL_ROOT="$HOME/ac-library"
```

`-- Sirkit Auto ACL:` に続くパスが今回使う場所です。共通の設定を変更すると、個別に指定した機能を除く全機能に反映されます。同梱版に戻すには、リポジトリのルートで次を実行します。

```sh
unset ACL_ROOT
cmake -S Auto/template -B Auto/work/.cmake -DACL_ROOT=
```

### 機能のフォルダからビルドする

例えば `Auto/work/weighted_automaton/` では、編集後に次の2行を実行します。

```sh
cmake --build build
printf 'aabbb\n' | ./build/weighted_automaton  # 6
```

`build is not a directory` や `could not load cache` と表示されたら、現在のフォルダが `Auto/work/<機能名>/` か確認してください。`build/` がない場合や、以前の手順で作業用ファイルだけを作った場合は、リポジトリのルートで[初回設定](#cmake-の初回設定)を再実行します。

この機能だけ別の ACL を使う場合は、機能のフォルダで `cmake -S . -B build -DACL_ROOT=/path/to/ac-library` を実行します。個別の指定は共通の設定より優先されます。共通の設定に戻すには、同じフォルダで `cmake -S . -B build -DACL_ROOT=` を実行します。

### 機能を選んでビルドする

リポジトリのルートからも同じ機能をビルドできます。例えば、二進文字列に `101` が含まれるかを調べるには、次の2行を使います。

```sh
cmake --build Auto/work/.cmake --target dfa
printf '1101\n' | ./Auto/work/dfa/build/dfa  # 1
```

別の機能を試すには、コマンドの `dfa` を表のターゲット名に置き換えてください。`cmake --build Auto/work/.cmake` で全機能をまとめてビルドできます。

| ターゲットと原本 | 計算する内容 | 入力例 | 出力 |
| --- | --- | --- | --- |
| [array_dp](template/array_dp/) | 全連続区間の積の総和 | `3 2 3 4` | `51` |
| [weighted_automaton](template/weighted_automaton/) | 部分列 `ab` の個数 | `aabbb` | `6` |
| [dfa](template/dfa/) | 連続する `101` があれば1、なければ0 | `1101` | `1` |
| [recurrence](template/recurrence/) | 0番目を0、1番目を1としたフィボナッチ数 | `10` | `55` |
| [sparse_interpolation](template/sparse_interpolation/) | 多項式 $3-2x+7x^{1000}$ の値 | `-1` | `12` |
| [interval_monoid](template/interval_monoid/) | 空でない連続区間の和の最大値 | `5 -2 3 -1 4 -5` | `6` |
| [incremental](template/incremental/) | 窓の要素を更新した後の合計 | `push 7` | `7` |
| [greedy](template/greedy/) | 仕事を並べ替えた後の完了時刻の重み付き和 | `2 7 1 2 9` | `27` |
| [oracle_batch](template/oracle_batch/) | 指定した長さの二進文字列のうち、連続する `11` を含まないものの個数 | `5` | `13` |

自動DP、配列の自動DP、フィボナッチ数、多項式、窓の合計は 998244353 で割った余りを返します。

- `incremental` は1行に1操作を読み、その直後の合計を出します。`push x` で末尾に追加し、`pop` で先頭を削除します。`slide x` は空でない窓で先頭を削除し、末尾に `x` を追加します。生成ヘッダーは ACL の `<atcoder/modint.hpp>` を使います。
- `greedy` の入力は仕事の数と、各仕事の所要時間・重みの組です。費用が符号なし64ビット整数に収まる例を使ってください。
- `oracle_batch` は長さ0〜16の答えをビルド時に並列計算します。解答プログラムでは、指定した長さに対応する答えを表から取り出します。

`*_generate.cpp` または `.hpp.in` を編集したら、同じ `cmake --build` コマンドでヘッダーを再生成できます。`*_solution.cpp` だけを編集した場合はヘッダーの再生成を省きます。

#### 自動DP

```sh
cmake --build Auto/work/.cmake --target weighted_automaton
printf 'aabbb\n' | ./Auto/work/weighted_automaton/build/weighted_automaton  # 6
```

[weighted_automaton_generate.cpp](template/weighted_automaton/weighted_automaton_generate.cpp) で文字集合 `alphabet`、愚直解に渡せる長さ `max_length`、愚直解 `brute` を変更します。例では ACL の `modint998244353` を使い、`aabbb` から順に `a`、`b` を選ぶ方法を数えます。[weighted_automaton_solution.cpp](template/weighted_automaton/weighted_automaton_solution.cpp) に解答の入出力を書きます。

#### 区間モノイド

```sh
cmake --build Auto/work/.cmake --target interval_monoid
printf '5\n-2 3 -1 4 -5\n' | ./Auto/work/interval_monoid/build/interval_monoid  # 6
```

[interval_monoid_generate.cpp](template/interval_monoid/interval_monoid_generate.cpp) で愚直解と入力例を変更します。[interval_monoid_solution.cpp](template/interval_monoid/interval_monoid_solution.cpp) は要素数と各要素を読み、空でない連続区間の和の最大値を出力します。要素数が0のときは `EMPTY` を返します。

### ヘッダーだけを生成する

リポジトリのルートでは、ターゲット名の末尾に `_header` を付けます。提出用ファイルを更新するには、`_header` を外してビルドします。生成したヘッダーには解答用の `main` は含まれません。例えば `cmake --build Auto/work/.cmake --target dfa_header` の出力先は `Auto/work/dfa/build/dfa.hpp` です。

| コマンド | 出力先 |
| --- | --- |
| `cmake --build Auto/work/.cmake --target weighted_automaton_header` | `Auto/work/weighted_automaton/build/weighted_automaton.hpp` |
| `cmake --build Auto/work/.cmake --target interval_monoid_header` | `Auto/work/interval_monoid/build/interval_monoid.hpp` |

### 自分の問題に合わせる

別の場所で作業するときは、使う機能のフォルダから `CMakeLists.txt`、2つの `.cpp`、`.hpp.in` の4ファイルをコピーします。編集内容を引き継ぐ場合は `Auto/work/<機能名>/` から、原本から始める場合は `Auto/template/<機能名>/` からコピーしてください。コピー先で `SIRKIT_ROOT` にライブラリのルートを指定します。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DSIRKIT_ROOT=/path/to/sirkit-cpp-library
cmake --build build
```

ひな形の `@NAME@` には、生成側の `render_header` に渡した `NAME` の値が入ります。例えば DFA の状態数をヘッダーに残すには、次の2か所を変更します。

1. `dfa.hpp.in` に `// 状態数 @STATE_COUNT@` と書きます。
2. `dfa_generate.cpp` の `render_header` の置換一覧に `{"STATE_COUNT", std::to_string(dfa.state_count())}` を追加します。

状態数をビルド時に確認するだけなら、生成側で `std::cerr` に出してください。自動DPと区間モノイドでは `@BODY@` に生成したコード全体が入ります。

[自動DPの CMakeLists.txt](template/weighted_automaton/CMakeLists.txt) では、次の1行で生成とビルドの手順を登録します。`weighted_automaton_generate.cpp` と `weighted_automaton.hpp.in` から `weighted_automaton.hpp` を生成し、そのヘッダーを使って `weighted_automaton_solution.cpp` をコンパイルします。

```cmake
sirkit_auto_template(weighted_automaton)
```

コピー先では、生成ヘッダー、提出用ファイル、実行ファイルが `build/` の直下にできます。ACL の場所を指定するときは、初回の設定に `-DACL_ROOT=/path/to/ac-library` を追加してください。

## マニュアルの例を動かす

自動DPの使用例では、AtCoder の「We Love ABC」を解く関数を生成し、手書きの `main` から呼び出します。[ABC104 D の使用例](weighted_automaton.md#使用例)

ほかのツールでは、マニュアルから `int main()` を含む例を1つ選び、リポジトリのルートに `example.cpp` として保存します。C++20 に対応するコンパイラで次を実行します。Auto はリポジトリ内の数学ライブラリも使うので、インクルード先にはルートも指定します。

```sh
c++ -std=c++20 -O2 -pthread -I Auto/include -I . example.cpp -o example
./example
```

## 候補を採用する前に確認する

| `Assurance` | 結果の読み方 |
| --- | --- |
| `proven` | API の前提を証明できれば、対象の入力全体に結果を使えます。 |
| `empirically_verified` | 照合した入力で一致しました。境界ケースや別の小入力も愚直解と比較します。 |
| `unverified` | 候補を得た段階です。学習に使っていない入力を用意して照合します。 |
| `probabilistic` | 誤り確率の上界がある方式を表す予約値です。 |

漸化式や疎補間など、戻り値が `std::optional` の機能では `std::nullopt` が候補を採用できなかったことを表します。学習入力と照合入力を見直し、次に探索する範囲を広げます。照会回数や作業領域の上限を超えると例外が出ます。状態数や次数の上限を緩くすると、愚直解の呼び出しが大きく増える機能があります。愚直解には、同じ入力に同じ値を返す関数を使います。

## 付属デモとテストを実行する

`Auto/` のテンプレートテストは `Auto/template/` の原本を使うので、作業用のファイルを編集しても結果に影響しません。リポジトリのルートから次を実行します。自分のプロジェクトでは `add_subdirectory` で `Auto/` を追加し、プログラムに `sirkit_auto` をリンクできます。

```sh
cmake -S Auto -B Auto/build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build Auto/build
Auto/build/auto_demo
ctest --test-dir Auto/build --output-on-failure
```

`auto_demo` は部分列の個数、漸化式、疎多項式、DFA を順に試します。`ctest` は単体テスト、入出力テスト、デモを実行します。`Auto/build/auto_dfa_dot > automaton.dot` で DFA の状態遷移図、`Auto/build/auto_synthesis` で区間集計、窓の更新、貪欲法のデモも確認できます。mainへのプルリクエストでは、GCCとClangでテストと生成ヘッダーの単独ビルドを行います。 [デモのソース](examples/demo.cpp)・[区間・増分・貪欲法の合成](synthesis.md)

### 自分の入力で試す

`auto_cases` は起動時に小さな例から計算方法を推定し、標準入力の各行に対して答えを1行ずつ返します。推定に使う例や愚直解を変えたいときは、[tests/cases.cpp](tests/cases.cpp) の同名の関数を編集して再ビルドしてください。

コマンド末尾の引数で試す問題を選べます。例えば `dfa` で次の2行を入力すると、`101` を含む `1101` には1、含まない `1100` には0を返します。

```sh
printf '"1101"\n"1100"\n' | Auto/build/auto_cases dfa
```

| 引数 | 入力の1行 | 出力 |
| --- | --- | --- |
| `weighted` | `a` と `b` からなる文字列 | 部分列 `ab` の個数 |
| `dfa` | `0` と `1` からなる文字列 | 連続する `101` を含めば 1、含まなければ 0 |
| `recurrence` | 非負整数 `n` | 0, 1 から始まるフィボナッチ数列の第 n 項（0 始まり） |
| `sparse` | 整数 `x` | `3 - 2x + 7x^1000` の値 |
| `monoid` | 要素数 `n` に続けて整数を n 個 | 空でない連続部分列の和の最大値。n = 0 なら `empty` |
| `incremental` | `push x`（末尾に追加）、`pop`（先頭を削除）、`slide x`（先頭を削除して末尾に追加） | 操作後の列の総和 |
| `greedy` | 仕事の数 `n` に続けて、所要時間と重みの組を n 組 | 仕事を順に処理するときの「完了時刻 × 重み」の総和の最小値 |

文字列は二重引用符で囲み、空文字列は `""` と書きます。数値は空白で区切ります。`weighted`、`recurrence`、`sparse`、`incremental` の答えは 998244353 で割った余りです。

`incremental` だけは空の列から始めて前の行の結果を引き継ぎます。空の列での `pop` は何もせず、`slide` は列に要素があるときだけ使えます。`greedy` の所要時間は正、重みは非負です。`monoid` の和は符号付き64ビット、`greedy` の時刻と費用は符号なし64ビットに収まる値で試してください。

### 期待出力と照合する

`Auto/tests/cases/` に引数ごとの入力（`.in`）と期待出力（`.out`）があります。次の1行目で付属の入力に対する答えを表示し、2行目で7種類すべての出力を照合できます。

```sh
Auto/build/auto_cases weighted < Auto/tests/cases/weighted.in
ctest --test-dir Auto/build -R '^auto_case_' --output-on-failure
```

ケースを追加するときは、入力を `.in` に、手計算や全探索などで別途求めた答えを `.out` の対応する行に書いてください。入力と期待出力だけを変えた場合は再ビルド不要です。

## ベンチマーク

`-DSIRKIT_AUTO_BENCHMARKS=ON` を指定してビルドすると、`auto_bench_dfa` と `auto_bench_recovery` を実行できます。後者は線形 DP の照会数、既存の密補間との比較、漸化式の逐次計算と区間積の比較を出力します。

Core i9-14900K の論理 CPU 12 に固定し、GCC 15.2 の Release ビルドで9回測った中央値です。次数8192の2項式では、疎補間が4照会で 0.109 ms、密補間が8,193照会で 6.714 ms でした。次数32では密補間の方が速い結果でした。これらの時間には、疎補間で使う原始根の準備も含まれます。位数・係数次数ともに1の漸化式で第10万項を求めると、逐次計算は 6.406 ms、行列区間積は 0.126 ms でした。

線形 DP の例では状態数上限10から3次元の表現を得るのに4,095回照会しました。長さ19以下をすべて列挙した場合の照会数は1,048,575回です。後者は計算値です。状態数上限だけを使う DFA の例では、上限を2から14に緩めると照会数は7回から32,767回に増えました。

## 関連研究と適用範囲

- 遅延セグメント木へ拡張するには、区間更新を要約に作用させる規則も必要です。 [AutoLifter](https://arxiv.org/abs/2202.12193)・[SyGuS](https://doi.org/10.1109/FMCAD.2013.6679385)
- 組合せ最適化 DP で候補を枝刈りするには、後続の遷移でも保たれる優越関係が必要です。 [MetHyl](https://arxiv.org/abs/2202.12208)
- 木への拡張には、部分木の差を区別するための照会が要ります。min-plus などの半環では、除算を使う行消去を適用できません。
- 式の簡約では、同じ値を表す式を同じグループにまとめる手法があります。簡約の正しさは、使用する書き換え規則が元の式と同じ値を保つことに依存します。 [egg](https://homes.cs.washington.edu/`cnandi/docs/popl21-cr.pdf)

## ライセンス

このフォルダの実装は [CC0-1.0](../LICENSE) です。参考文献の数学的仕様に基づいて実装し、第三者の実装コードは取り込んでいません。線形代数、漸化式、数論、多項式にはリポジトリ内の実装を再利用します。
