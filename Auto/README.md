# 愚直解からのアルゴリズム推定・合成

`Auto/` は、小さい入力を解く愚直解や数列のサンプルから、競技プログラミングの高速解の候補を作るためのライブラリです。愚直解は C++ の関数として渡します。文字列を扱う機能では照会に使うアルファベットも指定します。

## ビルドと使用例

リポジトリのルートで次を実行します。C++20 と CMake が必要です。

```sh
cmake -S Auto -B Auto/build -DCMAKE_BUILD_TYPE=Release
cmake --build Auto/build
ctest --test-dir Auto/build --output-on-failure
Auto/build/auto_demo
Auto/build/auto_demo --emit-weighted > weighted_evaluate.hpp
Auto/build/auto_dfa_dot > automaton.dot
Auto/build/auto_synthesis
Auto/build/auto_synthesis --emit-monoid > interval_monoid.hpp
```

`auto_demo` は4機能の実行例です。自分の愚直解を試すときは [デモのソース](examples/demo.cpp) のコールバックを差し替えます。自分の CMake プロジェクトからは `sirkit_auto` をリンクするか、`Auto/include` とライブラリのルートをインクルードパスに加えます。

`--emit-weighted` は復元した係数と評価関数 `sirkit_synthesized::weighted_evaluate(word)` を含むヘッダーを出力します。このヘッダーは標準 C++ だけでコンパイルでき、愚直解や探索器への依存がありません。

`auto_synthesis` では区間モノイド・窓の増分処理・貪欲な整列規則の例を実行できます。 `--emit-monoid` は推定したモノイドを単独の C++ ヘッダーに出力します。 [区間・増分・貪欲法の合成とオラクルの並列評価](synthesis.md)

## 結果の保証

| `Assurance` | 保証の範囲 |
| --- | --- |
| `proven` | API に明示された前提が成り立てば、対象の入力全体で正しい |
| `probabilistic` | 誤り確率の数学的上界を与える方式のための値 |
| `empirically_verified` | 実際に照合した有限個のサンプルで一致した |
| `unverified` | 候補は得られたが、正当性を評価するための照合が不足している |

今回の機能は `probabilistic` を返しません。疎補間では乱択で因数分解を進め、得られた根と復元値を検査します。推定や疎補間で候補を得られない場合の戻り値は `std::nullopt` です。照会数や作業領域の上限を超えると例外が発生します。オラクルには同じ入力に同じ値を返す関数を渡してください。

## 線形オートマトンと DP の復元

`recover_weighted_automaton<Field>(alphabet, state_bound, oracle, options)` は、有限体上で `f(w) = α M(w) η` を満たす線形表現を復元します。文字を1個読むたびに対応する行列を掛け、最後に `η` との積を取ります。結果から初期ベクトル、遷移行列、出力ベクトルが取得できます。 `evaluate(w)` は復元済みの表現で値を求めます。

接頭辞を `u`、接尾辞を `v` とする Hankel 行列の要素 `H[u,v]` に `f(uv)` を置きます。目標の状態次元が高々 `D` なら、長さ `D-1` 以下の接尾辞で到達状態を観測する成分を張れます。長さを1ずつ増やすと観測部分空間も広がり、新しい方向が増えなかった時点で文字による遷移を追加しても広がりません。

そこで各接頭辞を、短い接尾辞すべてに対する値の列で表します。既知の行の一次結合になる接頭辞については、その先の遷移も一次結合で得られるので探索を打ち切れます。独立な行だけを伸ばし、文字を1個加えた結果を基底に戻す線形方程式から遷移行列を求めます。Hankel 行列の階数が表現の最小次元になるため、仮定を満たせば `assume_state_bound = true` で求めた状態数は最小です。

アルファベットの大きさを `k`、復元次元を `r`、長さ `D-1` 以下の接尾辞の個数を `K` とします。基底構築で照会する語は追加の確認用入力を除き高々 `(1+kr)K` 個です。同じ語の値は再利用します。行の消去と遷移の構成には `O((1+kr)K(1+r) + (k+1)r³)` 回の体演算を使います。密行列による1語の評価は語長 `L` に対して `O((1+L)(1+r²))` 時間です。

復元後は照会済みの語をすべて照合します。語が多く、接頭辞ごとの状態を保存できる場合は、語を辞書順に並べて共通接頭辞までの状態を使い回します。語数を `q`、総バイト数を `b`、異なる空でない接頭辞の個数を `u` とすると、辞書順の整列と照合に `O(q+b+ur²+qr)` 時間かかります。接頭辞ごとの状態が領域上限に収まらない場合や語が少ない場合は、2本の作業用ベクトルで語を順に照合します。 [文字列の基数ソート](../String/String_Radix_Order.cpp)

ある1語 `w` だけで 1 を返す関数は次元 `|w|+1` の表現を持ちます。値の照会だけで零関数かどうかを判定する決定的な手順は、長さ `D-1` 以下の語をすべて照会する必要があります。未照会の語が1つでも残ると、その語でだけ値が 1 の関数を区別できないからです。したがって最悪でも `K` 回の照会が必要です。

`random_suffix_trials` を使うと、固定できる乱数シードで接尾辞を抽出して候補を作れます。その場合は `assume_state_bound` を設定できず、保証は照会済みの語に限ります。`validation_words` には別に照合したい語を渡せます。`serialize_weighted_automaton` と `deserialize_weighted_automaton<Mod>` は素体のモデルをテキストで保存・復元します。復元に用いた前提や保証は利用側で管理してください。 [maspy による解説](https://maspypy.com/ecottea_dp_estimate_method)・[Beimel ほかの論文](https://doi.org/10.1145/337244.337257)・[Worrell の解説](https://www.cs.ox.ac.uk/james.worrell/MA-learning.pdf)

## 多項式係数の漸化式

`guess_polynomial_recurrence<Field>(samples, order, degree, options)` は、`Σ p_j(n) a[n+j] = 0` を満たす係数多項式を探します。`search_polynomial_recurrence` は指定した範囲を漸化式の位数、係数多項式の次数の順に試します。`coefficients()[j]` は `p_j` の係数を定数項から並べた列です。`generate` で後続項を生成し、`term` で指定した項を求められます。

既知の各 `n` で式を立てると、未知の多項式係数に関する同次線形方程式が得られます。消去して零空間から候補を取り、全係数に共通する多項式因子を除きます。学習に使わなかった末尾の項で、正規化した式が未知項を予測できるか確認します。有限個の項から将来の挙動までは確定できません。漸化式の位数を `r`、係数多項式の次数を `d`、学習用の式数を `m`、確認用の式数を `h` とします。`W=(r+1)(d+1)` とすると、位数と次数の組を1つ試すのに `O(mW² + hW)` 回の体演算と `O(mW)` の作業領域を使います。

`p_r(n)=0` では式から次の項を割り出せないので、生成時は `RecurrencePole` を送出します。係数が定数の場合は既存の `LinearRecurrenceTerm` を使います。法 998244353 では `polynomial_recurrence_term_fast` で多項式行列の区間積を使えます。最高階の係数を遷移行列の各項に掛けて分母を後からまとめて割り、積が零なら接頭区間を二分探索して最初の極を報告します。 [Kauers・Koutschan の論文](https://www.algebra.uni-linz.ac.at/people/mkauers/publications/kauers22.pdf)・[Bostan・Gaudry・Schost の論文](https://specfun.inria.fr/bostan/publications/BoGaSc07.pdf)・[多項式行列の区間積](../Document/polynomial_matrix_product.md)

## 疎多項式補間

`interpolate_sparse<Field>(degree_bound, term_bound, oracle, options)` は、値を返す関数から単変数多項式の非零項を求めます。各変数の次数上限を配列で渡せば、多変数版を使えます。結果の `terms` には各項の指数と係数が入り、`evaluate` で値を求められます。

多変数の指数を混合基数の整数に写すと、単変数の指数として扱えます。素体の標数を `p` としたとき、`∏(degree_i+1) ≤ p-1` が必要です。この条件で指数が原始根の位数 `p-1` を法として衝突するのを防ぎます。

原始根の等比数列上で評価すると、各単項式はある比を持つ等比数列になります。その和に Berlekamp–Massey 法を適用して比の候補を得ます。比から離散対数で指数を復元し、Vandermonde 系から係数を求めます。2つの候補の差は項数上限 `t` の2倍以下の等比数列の和です。相異なる比に対する Vandermonde 行列は正則なので、先頭の `2t` 評価が一致する候補は同じ多項式です。次数と項数の上限が数学的に分かっている場合に `assume_bounds = true` を指定します。

学習の照会は高々 `2t` 回で、同じ点に戻る場合は値を再利用します。未使用点で確認する場合は `verification_queries` を指定します。多項式の因数分解に加え、符号化後の次数範囲を `D` とすると、指数復元は表を共有した Baby-step Giant-step 法で期待 `O((t+1)√(D+1))` 回の体演算とハッシュ表操作を行います。 [Ben-Or・Tiwari の原論文](https://doi.org/10.1145/62212.62241)・[Massey の原論文](https://www.isiweb.ee.ethz.ch/archive/massey_pub/pdf/BI411.pdf)・[van der Hoeven・Lecerf による有限体上の補間](https://www.texmacs.org/joris/ffsparse/ffsparse.html)

## 有限オートマトン学習

`learn_dfa(alphabet, membership, equivalence, options)` は、真偽を返す愚直解から完全 DFA を学習します。 `equivalence(candidate)` は候補と答えが異なる語を返し、反例がない場合は `std::nullopt` を返します。全入力での等価性を判定できる照会に `exact_equivalence = true` を設定すると、学習結果に最小 DFA の保証が付きます。判定後は `accepts` で語を評価し、`write_dot` で状態遷移を DOT 形式に出力できます。

接頭辞のあとに異なる接尾辞を付け、その真偽の組を表の1行にします。次の1文字を付けても表に同じ行があるよう接頭辞を増やし、今は同じ行でも1文字延ばすと区別できる状態があれば、その違いを表す接尾辞を足します。候補と目標で答えが異なる語が出たときは、その接頭辞を足すことで次の候補に反例を取り込みます。状態数 `n` と最長反例長 `L` に対して、等価性照会の内部コストを除く操作は多項式時間です。

`learn_bounded_dfa(alphabet, state_bound, membership, options)` は、状態数上限から必要な長さの語をすべて調べて等価性照会を代替します。2つの DFA の状態を合わせて `N` 個とすると、受理・非受理の分類を遷移先の分類で繰り返し細分できるのは高々 `N-2` 回です。したがって差があれば、長さがこの上限以下の語で見つかります。状態数上限を緩くすると照会数は指数的に増えます。 [Angluin の原論文](https://doi.org/10.1016/0890-5401(87)90052-6)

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
