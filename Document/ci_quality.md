# CIの品質検査

`main` 向けのPRでは、PRのベースコミットとマージ後のコードを比較し、変更の影響を受けるVerifyを選びます。ライブラリ本体や共通のコードが変わった場合は、それらを使うVerifyが対象です。Verifyの登録内容を変更した場合は、該当するVerifyを選びます。提出コードの共通生成処理、コンパイラの設定、同梱する外部ライブラリなどが変わると全件が対象になります。配布ZIPと生成物の整合性、Pythonのテスト、共通のAPI契約は毎回確認します。

最終チェック `Verify result` は各ジョブの結果を集約します。変更の影響を受けるコードがない場合も、その旨を記録します。対象や診断の詳細は各ジョブのSummaryと成果物（Artifact）で確認できます。成果物の保存期間は14日間です。

| 検査 | 対象・結果 |
| --- | --- |
| C++23 Verify | AMD64とARM64で対象の出力を照合する。両環境でGCC/Clang、通常/標準代替、入力検査有効/無効を試す。 |
| 配布8版の検査 | 対象原本の配布版で単独構文と登録済みの動作テストを確認する。AMD64・ARM64の両方で、LinuxはGCCとClang、WindowsはMSVCとClang、macOSはApple Clangとlibc++を使う。 |
| QEMU Verify | LoongArch64、RISC-V 64、POWER 64（リトルエンディアン）、s390x（ビッグエンディアン）で、対象Verifyの入力例と共通の移植性テストを実行する。 |
| 正常系・失敗系 | 入力例・契約テストと補足テストで、正常な結果や失敗時の例外・戻り値を照合する。 |
| Library Checker公式ケース | 変更の影響を受けるLibrary CheckerのVerifyを選び、各問題の全ケースを公式checkerで照合する。公式データの固定版やケース生成器を変更した場合は、Library CheckerのVerifyを全件選ぶ。実行上限は1ケース30秒。 |
| 最大規模・高負荷の入力を使う検査 | Unionfind、永続Union-Findを使うNo.2295、2次元・3次元累積和を別の方法で求めた正解と照合する。制限時間は1ケース60秒。 |
| ASan/UBSan | 通常版で入力検査を有効にして実行し、範囲外アクセス、解放後のメモリ参照、未定義動作を検出する。 |
| カバレッジ | 通常版で入力検査を有効にして、対象のソースファイルを測定する。行と直接分岐のカバレッジが両方とも100%であることを求める。計測漏れがあっても不合格とする。 |
| コーディング規約 | 通常版をC++ Core GuidelinesとGoogle C++ Style Guideに基づいて検査する。`Fast/` は対象外。 |
| 日本語文書 | PRで変更したMarkdownとサイトのHTMLテンプレートをyomiyasuで検査する。 |

GitHub Actionsでは、正答と実行上限を検査します。変更前後の時間は[手元の性能測定](#性能退行の検査)で比較できます。

[ライブラリページ](https://reinsirk.github.io/sirkit-cpp-library/)でライブラリごとの結果を確認できます。測定結果がない項目には「未測定」、Library Checker向けのVerifyが登録されていない場合は「無し」と表示します。オンラインのACは提出記録に基づきます。表示の詳細は[ページの生成と公開](library_pages.md)を参照してください。

```sh
python3 Scripts/ci_contracts.py --compiler g++ --output /tmp/contracts
python3 Scripts/ci_library_checker.py --all --base origin/main \
  --cache /tmp/library-checker-cache --output /tmp/official-cases
python3 Scripts/ci_quality_report.py --input /tmp/contracts --input /tmp/official-cases --output /tmp/quality
```

失敗系の集計には、契約テストと補足テストの結果を使います。対象の補足テストは[テスト一覧](../Verify/ci/coverage_tests.json)の `failure_tests` に登録してあり、カバレッジの測定時に実行します。例えば、無効な入力を渡した場合、メモリの確保やコールバックが失敗した場合、解が存在しない場合に、想定した例外や戻り値が得られるかを確認します。テストが異常終了した場合は不合格です。

公式ケースで記録するのは、起動と入出力を含むプログラム全体の実行時間です。ライブラリの操作ごとに時間を測る方法は[性能の測定手順](performance_measurement.md)で説明します。

差分のカバレッジは、レポートの `scope_sources` に列挙したソースファイルごとに判定します。複数のファイルに共通するコードを検査するために、測定対象外のファイルのテストも実行することがあります。その場合、対象外のファイルには失敗系テストの結果だけを表示し、カバレッジは「未測定」とします。測定対象のファイルで結果が欠けていれば不合格です。

## 日本語文書の検査

`Japanese documentation (yomiyasu)` ジョブは、実行するたびに[最新の正式リリース](https://github.com/nanaism/yomiyasu/releases/latest)を取得し、`yomiyasu_lint.py --fail-on error` を実行します。使ったタグとコミットSHAはジョブのSummaryで確認できます。

太字が表示されない書き方などの `error`、リリースの取得失敗、ツールの実行失敗があれば `Verify result` も失敗します。`warn` と `info` はジョブのログに表示されます。

文書を更新するときは[yomiyasuの手順](https://github.com/nanaism/yomiyasu/blob/main/docs/usage.md)に従い、推敲と最終稿の照合も行います。

## コンパイラとコンパイル引数

Linuxの一般設定はUbuntu 26.04でGCC 15（`g++-15`）とClang 18（`clang++-18`）を使います。配布版のMSVC検査はWindowsで実行します。

ARM64の一般設定は `ubuntu-26.04-arm` ランナーで実行します。レポートは `local-verify-arm64-` で始まるArtifactに保存し、実行したアーキテクチャはJSONの `provenance.runner_arch` に記録します。

各検査ジョブは同じPRのソースを取得して並行に実行します。ローカルVerify、Linuxの配布版検査、ASan/UBSan、カバレッジ、Clang-Tidyでは、各ジョブ内でも最大4件を並行実行します。PRの最終判定は、生成物の同期検査を含む全ジョブの完了後に行います。

一般設定では`-std=c++23`を指定します。以下はジョブごとの主な追加引数です。

| ジョブ | 引数 |
| --- | --- |
| ローカルVerify | `-O2 -Wall -Wextra`。検査有効版と検査省略版をそれぞれ生成して実行。 |
| 配布版の動作テスト | `-O2 -UNDEBUG`。配布版と検査設定に応じて`SKIP_RUNTIME_CHECKS`を指定。 |
| 正常系・失敗系 | `-O2 -UNDEBUG -USKIP_RUNTIME_CHECKS` |
| Library Checker公式ケース | `-O2 -DSKIP_RUNTIME_CHECKS= -DNDEBUG=` |
| 最大規模・高負荷の入力を使う検査 | `-O2 -DNDEBUG`。生成ソースで`SKIP_RUNTIME_CHECKS`を定義。 |
| ASan/UBSan | `-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer` |
| カバレッジ | Clangは`-O0 -g -fprofile-instr-generate -fcoverage-mapping`。GCCの補測は`-O0 -g --coverage`。 |

標準代替のVerifyと契約テストは、`-U__SIZEOF_INT128__ -DSIRKIT_FORCE_STANDARD_ARITHMETIC -DSIRKIT_LINE_CONTAINER_FORCE_PORTABLE -DSIRKIT_DISABLE_SIMD`を追加します。計装の主計測では`-UNDEBUG -USKIP_RUNTIME_CHECKS`も指定します。

Verifyごとに設定されたGCC用の`#pragma GCC optimize`は生成ソースに入ります。該当するプログラムでは、コマンドラインの`-O2`に加えてこの設定が適用されます。

### AtCoder設定

AMD64では選んだローカルVerifyをGCC・Clangの一般設定とAtCoder設定で実行します。

- GCCの`atcoder`はGCC 15を使い、`-fmodules`とGCC用のconstexpr上限を指定します。`-flto=auto`は2026年6月の公式更新でGCC設定から削除されました。[更新のお知らせ](https://atcoder.jp/posts/language_update20260616_jp)
- Clangの`atcoder-clang`はUbuntuのClang 21とlibc++を使い、`-fconstexpr-steps=524288`、`-flto=auto`、`lld`、`compiler-rt`、`libunwind`を指定します。選んだVerifyは検査有効・省略の両方で実行します。[AtCoderの言語設定](https://img.atcoder.jp/file/language-update/2025-10/language-list.html)

両設定で`-std=gnu++23 -O2 -Wall -Wextra -march=native`、`ATCODER`・`ONLINE_JUDGE`・`NOMINMAX`、自動変数のゼロ初期化、OpenMPなどを指定します。実行環境はUbuntuのCIランナーです。AtCoder固有の検索パス、Verifyで使わない外部ライブラリやプリコンパイル済み標準モジュールは省きます。

AtCoder設定の引数と正誤の結果は`atcoder-local-verify-`で始まるArtifactで確認できます。ライブラリページには一般設定の結果を掲載します。

```sh
python3 Scripts/ci_verify.py --compiler g++-15 --compile-profile atcoder --id fenwick_tree
python3 Scripts/ci_verify.py --compiler clang++-21 --compile-profile atcoder-clang --id fenwick_tree
```

## 配布版の構文・動作検査

各処理系で共通版と専用版を検査します。配布用の通常版は入力検査を有効にした場合と省略した場合の両方で、速度優先版は配布時の設定で実行します。専用の速度優先実装を持つ11本すべてを動作テストに含め、独立した参照実装の結果と照合します。無効な入力を使う失敗系のテストは、入力検査を有効にした版で実行します。

配布版の検査では、WindowsとARM64のmacOSは処理系とCPUの組み合わせごとに4ジョブ、Intel macOSは8ジョブに分けます。各ジョブの実行時間の上限は30分です。パス順に並べた原本を各ジョブへ1本ずつ順に割り振り、同じ原本の全構成を同じジョブで検査します。分割したArtifact名の末尾には、0から始まる分割番号を `-shard-N` の形で付けます。

`variant-builds-` で始まるArtifactに原本・生成物・動作テストのSHAと構成別の判定を保存します。WindowsのClangは対象CPUのMSVC ABIでビルドし、同じCPUのランナーで実行します。macOSは `macos-26`（ARM64）と `macos-26-intel`（AMD64）で、共通版とClang専用版の通常版・速度優先版を検査します。テンプレートが使うACLのリビジョンは `Verify/current/vendor/ACL_COMMIT` に記載しています。

リポジトリを取得した直後は、次の手順で配布版を生成して検査します。`/path/to/ac-library` はAtCoder Libraryの保存先に置き換えてください。原本を変更した場合は、最初のコマンドの代わりに[開発時の生成手順](development.md#最適化)を実行します。

```sh
python3 Scripts/generate_release_variants.py
python3 Scripts/verify_variants.py --compiler GCC --compiler Clang --syntax-only --run-tests \
  --acl-include /path/to/ac-library --output /tmp/variant-builds.json
```

Visual Studioの開発者コマンドプロンプトで実行する場合は、コンパイラの指定を `--compiler MSVC` に変更し、入出力先をWindowsのパスに置き換えます。

### QEMUとCPU別ソースの検査

QEMU Verifyでは、対象のVerifyをGCCとClangで各アーキテクチャ向けに静的リンクします。標準C++の代替実装を使い、入力検査を有効にした場合と省略した場合の両方で実行します。累積和、永続配列、高速入出力、動的ビット集合の独立テストは毎回実行します。実行件数はActionsのSummaryに表示し、Verifyごとの結果は `qemu-verify-<コンパイラ>-<アーキテクチャ>` に保存します。

CPU別ソースの検査では、ライブラリページと同じ処理で生成した動的ビット集合、GF(2)行列、集合冪級数のソースを使います。x86-64版とARM64版は対応するランナーで実行します。ARM64ではNeon経路に入ることも確かめます。「その他（標準C++）」はx86-64で実行し、RISC-V向けに `rv64gc` でビルドした結果はQEMUで検査します。

## 最大規模・高負荷の入力を使う検査

公式データ生成だけは子プロセスのスタックを512MiB以上（環境の上限内）にし、公式正解の深い再帰に対応します。提出プログラムの実行条件は変更しません。生成失敗時は終了コード・シグナル・ログSHAを記録し、生ログや公式入力は成果物へ含めません。

PRでは、選んだ問題ごとに公式ケースをすべて実行し、`info.toml` に記載された件数、入出力の組、各ファイルのハッシュを確認します。大規模なランダム入力や、実行時間の上限を超えやすい入力も含めます。`max_random` という名前のケースでも、NとQの両方が最大とは限りません。

Convolution (Large)は、固定した公式ジェネレーターと正解プログラムで1ケースずつ入出力を生成し、SHAの確認と判定を終えてから削除します。性能測定では先に公式入力のバイト数を1件ずつ調べ、最大入力と各系列の代表ケースを選んで再生成します。

大規模な入力を使うテストは、専用のジョブでGCCを使って1回だけ実行します。コンパイラごとの検査やサニタイザーの検査では繰り返しません。

- Unionfindでは、頂点数と操作数がともに200,000の場合や、経路圧縮前の平衡木を調べます。
- yukicoder No.2295では、頂点数が最大200,000、操作数が300,000の入力で成分の併合や過去の版の探索を試します。途中の積が64ビットを超える場合も含めます。
- 2次元累積和の検査には、ABC106 Dで都市500か所、列車200,000本、問い合わせ100,000件の入力を使います。
- 3次元累積和の検査には、ABC366 Dで一辺の長さ100、問い合わせ200,000件の入力を使います。

入力は実行時に生成し、リポジトリには保存しません。出力はすべて、別の方法で導いた式から求めた正解と照合します。結果はGitHub ActionsのSummaryと `stress-cases` の成果物で確認できます。

## ASan/UBSanとカバレッジ

`--output` には、まだ存在しないディレクトリを指定します。繰り返し実行するときは、前回と異なる出力先を使ってください。

```sh
python3 Scripts/ci_instrumented.py --mode sanitizers --compiler clang++-18 --output /tmp/sanitizers
python3 Scripts/ci_instrumented.py --mode coverage --compiler clang++-18 \
  --llvm-profdata llvm-profdata-18 --llvm-cov llvm-cov-18 \
  --gcc g++-15 --gcov gcov-15 --output /tmp/coverage
```

`--id` で個別のテストを、`--base` で基準コミットからの変更の影響を受けるテストを選べます。どちらも省くと全件を検査します。入力検査と `assert` を有効にし、テストが失敗した場合や結果が欠けた場合はCIを不合格とします。

PRでは、変更の影響を受けるソースを使うテストと、共通コードのカバレッジを補うテストを選びます。測定は4つのジョブに分け、担当するテストがないジョブも含めて結果を照合します。ソースが測定時と一致することを確認し、対象ファイルごとに行と分岐のカバレッジがともに100%かを判定します。

カバレッジはプログラムごとに測定し、元のソースの行や分岐ごとに結果をまとめます。分岐については、ソースに直接書かれた各条件が真と偽の両方になったかを調べます。マクロ展開の内部、検証用のコード、標準ライブラリ、同梱した外部ライブラリ、生成した派生版は対象外です。行カバレッジが100%でも、あらゆる入力を試したことにはなりません。実体化されていないテンプレートや一度も呼んでいないAPIが残る場合もあります。

ファイル別と関数別のLLVM計測を原本座標で照合します。全ビルド・全実体化でコンパイル時に確定した条件は実行時分岐を持たないため、座標と元の計測値をHTMLとJSONに残し、分岐件数には含めません。いずれかのビルドに実行時分岐があれば、実行回数が両側とも0でも計測件数に含めます。

`gcc_line_tests`に登録したテストは、同じ原本と入力をGCCでも検査有効で実行します。LLVMが計測した行で`gcov`に正の実行回数がある場合、行の到達に反映します。分母と分岐の計測値はLLVMの出力を使います。補った行と実行回数は原本別のHTMLとJSONで確認できます。

`gcc_unchecked_line_tests`では、登録した単独テストを`SKIP_RUNTIME_CHECKS`でも実行します。テスト側のassertは有効のまま、有効な入力の独立照合に成功した場合だけ正の行カウンタを反映します。検査有効の主計測は必須で、補った行はHTMLとJSONに計測設定を記録します。

`clang_unchecked_tests`では、検査有効版に加え、ライブラリの検査を省略したClang版を別の実行ファイルとして測定します。両方の実行とプロファイル生成を必須とし、テストのassertを有効にしたまま、原本の行・分岐位置ごとに実測結果を合わせます。

`clang_gnu23_tests`に登録したテストはClangで同じソースを`-std=c++23`と`-std=gnu++23`で別々にビルドします。GNU++23で追加検査するのは、標準ライブラリが`__int128`を整数型として扱うときに、精度を保つために座標差を整数のまま求める経路です。どちらも入力検査とassertを有効にし、両方のテストとプロファイル生成に成功した場合だけ、原本の行・分岐位置ごとに到達結果を合わせます。

`x86_baseline_tests`に登録したテストは、同じ計装バイナリをAVX2・POPCNTのないCPU設定のQEMUでも実行します。CPU機能の実行時判定から代替経路に入った回数を、ネイティブ実行のLLVMプロファイルと併合します。両方の実行・出力照合・プロファイル生成を必須にします。ローカルでの実行にも`qemu-x86_64`が必要です。

`x86_avx2_tests`に登録したテストは、検査有効のClangで`-mavx2`を指定した版もビルドし、AVX2対応のCPU設定のQEMUで実行します。コンパイル時にAVX2を選択する経路の実測を主計測に加えます。

`x86_binary128_tests`に登録したテストは、検査有効のClangで`-mlong-double-128`を指定した版も実行します。線分の判定で、113ビットの仮数の途中に0の桁が入る入力を実測します。テストで使う数学関数は、glibcのbinary128用関数を呼び出します。

`i386_tests`に登録したテストはClangの`-m32`で別途ビルドし、`qemu-i386`で実行します。LCAの祖先ラダー・祖先表、グラフのCSR、篩の表の容量検査などを32ビットの上限で測定し、64ビットの結果と同じ原本座標へ集計します。64ビット版と32ビット版の生プロファイルはそれぞれ対応するバイナリから出力します。Ubuntu 26.04では`g++-15-multilib`と`qemu-user`が必要です。

Dijkstraの距離上限を越える経路は、同じ内部テンプレートの上限を64とした小さいグラフで測定します。Bellman–Fordの独立実装で距離・経路・例外を照合します。公開APIは既定上限`2^60`を使い、その上限での頂点数の切り替え境界も配列を確保せず検査します。

合格条件は行・分岐とも100%です。到達件数と計測件数が一致するかで判定するため、百分率の丸めは判定に影響しません。選択した原本の未計測、計測行が0行の原本、翻訳単位の計測漏れも不合格です。分岐を持たない原本は、計測した行が1行以上あり、すべての行に到達した場合に分岐条件を満たします。実行の成否とカバレッジの判定は別に記録し、カバレッジが不足した場合も、件数とHTML・JSONを残します。ライブラリページも同じ条件で表示し、旧形式のPASSを100%到達と読み替えません。

GitHub Actionsでは `--jobs 4` を指定し、カバレッジのテストを最大4件並行して実行します。制限時間は入力ごとに240秒です。各ソースファイルについて全テストの実行結果をまとめ、各行を実行したか、各条件が真と偽の両方になったかを確認します。手元では `--jobs` で同時実行数を変更できます。

AVX2・POPCNTを無効にしたQEMUの補足テストでは、公式アーカイブから取得した汎用AMD64のヘッダー・起動用オブジェクト・計装ライブラリでビルドし、汎用AMD64の動的ローダーとC/C++ランタイムで実行します。Ubuntu 26.04のクラウドイメージに含まれるAMD64v3の起動用オブジェクトを使うと、そのCPU要件が実行ファイルにも入ります。[Ubuntu 26.04のリリースノート](https://documentation.ubuntu.com/release-notes/26.04/summary-for-lts-users/#cloud)

役割のない到達不能コードは削除します。コンパイラや設定によって実行される箇所は、対応する構成で測定します。公開APIの前提と実装の不変条件から到達不能と証明した計測位置は、理由を添えて[除外記録](../Verify/ci/coverage_exclusions.json)へ登録し、分母から引きます。登録は原本のSHA-256、計測位置、証明の理由を持ちます。原本のSHAが変わった場合や登録箇所に実行が到達した場合はCIが失敗します。計測結果に該当位置がなければ分母は変わりません。除外前の計測値はJSON、除外位置と理由は原本別のHTMLとJSONに残します。

各ファイルを単独で使えるように、複数のファイルに同じコードを収録することがあります。プリプロセッサの条件とインクルードガード内の全文が一致すれば、対応する行と分岐をどれか1つのファイルで実行した結果を、ほかのファイルにも反映します。到達不能の証明も共有しますが、実際に実行された箇所はカバレッジの分母に残します。

カバレッジの測定には、Verifyに登録した入力、[単体テスト](../Verify/ci/coverage_tests.json)、6件のAPI契約テストを使います。単体テストでは、別の方法で求めた正解との一致、境界値での動作、例外の種類、メモリの確保に失敗した後の状態などを確認します。これらのテストは提出用コードの一覧には含めません。`instrumented-coverage/html/index.html` でファイルごとのカバレッジと実行した行・分岐の数を確認できます。未実行の箇所があるセルは赤く表示され、詳細ページから該当する最初の行や分岐に移動できます。公式テストケースは別のジョブで実行します。

## C++のコーディング規約

[C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines)と[Google C++ Style Guide](https://google.github.io/styleguide/cppguide.html)を参考に、[clang-tidy](https://clang.llvm.org/extra/clang-tidy/)で検査します。ルールはリポジトリのルートにある `.clang-tidy` で管理します。通常版のテンプレートは、Verifyで実際に呼び出す型や引数で実体化して調べます。

```sh
python3 Scripts/ci_cpp_guidelines.py --guide core --clang-tidy clang-tidy-18 --output /tmp/core
python3 Scripts/ci_cpp_guidelines.py --guide google --clang-tidy clang-tidy-18 --output /tmp/google
```

所有権・スライシング・仮想デストラクタ・move後の使用など、重大な項目を必須検査にします。初期化・コピー・キャストの改善候補も表示します。形式規則との衝突は[方針の一覧](cpp_style_policy.md)へ記録し、採否を相談します。自動検査で両ガイド全体への準拠を保証しません。`Fast/`と`Variants/`、vendor、連結提出コードは作法の診断対象外です。

確認済みの誤検出は`Scripts/ci_cpp_guidelines_exceptions.json`に理由・位置・診断・原本SHAを限定して保存し、レポートからは消しません。原本や診断が変わると例外は失効します。重大な規則が設定から抜けた場合も検査を失敗させます。

## 性能退行の検査

現行版の実行時間をケースごとに調べるには、[性能の測定手順](performance_measurement.md)を参照してください。

高速化の採否を決めるときは、改修直前のコミットを `base` に指定します。次の例では、作業ツリーがきれいな状態で `base=$(git rev-parse HEAD)` を実行してから改修します。未コミットの変更がある場合は改修直前のソースを別途保存し、同じ計測コードで比較してください。

手元での比較には、通常版の各ライブラリに対応するVerifyプログラムを使います。Library Checkerに対応している場合は、公式入力のうち、小さな例、ファイルサイズが最大のケース、生成方法ごとの代表例、特に時間のかかるケースを選びます。ほかのライブラリには、何度でも同じ入力を生成できるテストを用意しています。

```sh
python3 Scripts/ci_performance_all.py --base "$base" --compiler g++ \
  --cache /tmp/all-performance-cache --output /tmp/all-performance
```

変更前と変更後のプログラムを、同じ入力、コンパイラ、設定で交互に実行します。原則として、両方で同じ `main` 関数と入出力処理を使います。旧APIでしかビルドできない場合は、同じ問題の入出力で照合した旧版の検証プログラムを使い、出典とハッシュをJSONに記録します。

既定ではウォームアップを1回行った後、3回測ります。Verify全体については、起動と入出力を含む経過時間と、子プロセスのCPU時間を記録します。入力生成、コンパイル、正解判定の時間は除きます。

Library Checker以外の問題では、既存の検証プログラムが呼び出す操作を測ります。入力の規模と問題の制約を確認した結果はJSONに記録します。現行版のライブラリ、ケース、測定値のいずれかが欠けていれば検査は失敗します。小さな入力で動作を確認しただけのケースは、全件測定の件数に含めません。

LCAの構築と照会にかかる時間を別々に測る方法は、[Google Benchmarkの使用例](performance_measurement.md#google-benchmarkでライブラリ本体を測る)で説明します。Fenwick Tree、Union Find、Rolling Hashには次のスクリプトも使えます。測定にはデータ構造の構築、操作、破棄、結果のチェックサムの計算を含めます。入力の生成、別の方法による正解の計算、プロセスの起動、入出力にかかる時間は除きます。

```sh
python3 Scripts/ci_benchmark.py --base "$base" --compiler g++ --output /tmp/kernel-performance
```

3つのライブラリで各14ケース、計42ケースを実行します。入力の大きさは小規模から200万要素までとし、2のべき乗の前後も調べます。200万要素はCIでのテスト用に決めた上限です。APIや提出先の問題ごとに実際の上限は異なります。

- Fenwick Treeでは、空区間、全区間、両端の要素を調べます。長さを2進表記したときに1が多い接頭辞や、正負の値を交互に加算する場合も試します。
- Union Findでは、ランダムな順や番号順の併合、平衡木を作った直後の経路圧縮前の探索、別の成分に属する頂点の照会、併合済みの頂点の再併合を試します。
- Rolling Hashでは、ランダムな文字列、同じ文字の繰り返し、末尾だけが異なる長い文字列、NULや最上位ビットが1のバイトを含む列を使います。文字列の両端でも動作を確認します。

`--quick`は小規模なローカル確認用です。

Verify全体は子プロセスのCPU時間、本体はテスト用プログラム内の経過時間を使います。ライブラリとコンパイル設定の組み合わせごとに、比較可能な全ケースで反復測定の中央値を求めます。最も遅いケースが両版で異なる場合も、基準版と現行版それぞれの中央値の最大値を比べます。

ローカルでは各ケースと最大値の両方を判定します。上限はそれぞれの基準値に、基準値の5%と最小許容幅の大きい方を加えた値です。最小許容幅はVerify全体で100 µs、本体で5 µsです。

例えば、ケースAが100 msから70 msに短縮しても、ケースBが10 msから90 msに延びたら再測定します。上限を超えたケースと、両版で最大値を記録したケースを選び、実行順を逆にしてもう一度測ります。初回と再測定の全測定値から中央値を求め直し、どれか一つでも上限を超えれば退行と判定します。

本体の測定では、C++側で計測直前に同じ処理を1回実行して正答を照合します。Python側で追加のプロセスを起動する回数は既定で0回です。`--warmups` で変更できます。Verify全体の測定は従来どおり既定で1回ウォームアップします。

`summary.md` と `result.json` には、ケースごとの結果と、各版で最も時間がかかったケースを記録します。比較元にコードがない場合や、旧版の出力が別の方法で求めた正解と一致しない場合は、理由とともに「比較不能」と表示します。現行版に誤答、ビルドの失敗、測定漏れのいずれかがあれば不合格です。
