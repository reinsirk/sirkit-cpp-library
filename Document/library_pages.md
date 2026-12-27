# ライブラリページ

[competitive-verifier 4.2.2](https://github.com/competitive-verifier/competitive-verifier/tree/v4.2.2)を使い、API・使用例・ソース・検証結果を掲載します。説明の原本は`Document/`に置き、ページ用の複製は生成時だけ作ります。

[ページタイトルの設定](../.competitive-verifier/page-titles.json)で、同じ文書を参照する複数のファイルに別々のページ名を付けられます。一覧と各ページの見出しには同じ名前を使います。Verifyで同じ問題を扱うページが複数ある場合は、問題名にファイル名を添えて区別します。

用途別にファイルが分かれている場合は、[文書の設定](../.competitive-verifier/page-documents.json)で `Document/pages/` のガイドを割り当てます。各ページには、そのファイルで使えるAPIと使用例を載せます。操作ごとにシグネチャ、使い方、制約、計算量を示し、別名やオーバーロードは同じ節にまとめます。検証結果は本文の後に折り畳んで表示します。「ソースのAPI注記」には、同梱する型や関数も含め、ソースファイルの冒頭にある説明をそのまま使います。

## ライブラリを探す

トップページと各版の一覧にある「Auto の使い方」から、愚直解をもとにアルゴリズムを推定・合成する方法を調べられます。ガイドでは、復元や合成に必要な条件、C++の使用例、結果が保証される範囲を説明します。

トップページと各版の一覧にある検索欄では、ライブラリ名、ファイルパス、略称のほか、「最短パス」「セグメントツリー」といった別名や、「隣り合う要素を合体」のような操作でも検索できます。

例えば `点加算 区間和` と入力すると、空白で区切った両方の語に合う候補が表示されます。入力した語に直接一致する候補が先に並びます。各版の一覧から検索すると、その版のダウンロードリンクも表示されます。

ライブラリを追加したら、[検索キーワード](../.competitive-verifier/page-keywords.json)に原本のパスと関連語を登録します。別名や略称、日本語と英語の呼び方、問題文で使われる表現を含めます。追加した語で対象のライブラリが上位に出ることを確かめます。PRの生成物検査では、原本の一覧とキーワード登録を照合します。

## コードをダウンロードして使う

トップページで、実行環境に合わせて「x86-64」「ARM64」「その他（標準C++）」のいずれかを選びます。次に、通常版か速度優先版を選び、コンパイラに合う一覧を開きます。APIの説明を読んだ後も同じ版の一覧に戻れます。

x86-64版とARM64版には、対象CPU向けのSIMD実装と標準C++の実装が含まれます。CPUやコンパイラが拡張命令に対応していない場合は標準C++の実装を使います。RISC-Vなどでは「その他（標準C++）」を選んでください。必要なSIMD命令やビルド条件は各ライブラリの説明に記載しています。

通常版は既定で入力を検査します。ライブラリのコードを貼り付ける前に `#define SKIP_RUNTIME_CHECKS` と書くと、一部の検査を省略できます。競技プログラミングの提出向けに用意した速度優先版では、生成時にこれらの検査を取り除きます。メモリの解放を省く実装もあるので、[各版の入力検査とメモリ管理](fast_variants.md)を確認してください。

ダウンロードできるのは、サイトに同梱した `.cpp` ファイルです。各CPU向けに、通常版と速度優先版のそれぞれでコンパイラ共通版とGCC・Clang・MSVCの各専用版を用意しています。CPUが違っても内容が同じファイルは共用します。サイトの生成時に、原本と各配布ファイルのSHA-256、リンク先、ダウンロードするファイルの内容を確認します。APIの説明と検証結果は通常版のものです。

表示中のコードやダウンロードした `.cpp` はそのまま解答に貼り付けられます。他のSirkitライブラリに依存する場合も、必要なコードは同じファイルに含まれています。標準ライブラリやコンパイラが提供するヘッダーは `#include` で読み込みます。テンプレート引数に `Mint` を取るライブラリでは、使用する型を指定してください。複数のライブラリをまとめるには[結合スクリプト](bundling.md)を使えます。

## 検証結果とバッジの見方

ライブラリ一覧のチェックマークは通常版の検証結果を示します。現行のコードでACを確認できたVerifyが1件以上あると「現行ACあり」と表示します。AtCoderでは、提出者が現行版のコードを使ったことを確認し、判定を記録したACも含めます。手元での検証に合格したことを示す表示は「通常版のローカルVerify通過」です。

「Verifyプログラムと検証結果」から、各プログラム、提出先の問題、記録済みの提出結果を開けます。現行ACの各行にもチェックマークを付けます。

トップページのバッジから、ライセンスの内訳、最新リリース、main向けPRのVerify実行履歴を開けます。

「Last Commit」は、トップページではサイトの生成に使ったコミット、各ライブラリのページではそのソースを最後に変更したコミットを示します。バッジを選ぶとGitHubで該当するコミットを開けます。

| 項目 | 内容 |
| --- | --- |
| オンラインVerify | 現行の提出用コードと保存済みの判定記録を照合して、旧版のACと区別します。 |
| 正常系 | 入力例、別の方法で求めた正解、入力検査を有効にした契約テストで結果を確認します。 |
| 失敗系 | 契約テストと補足テストで、想定した例外が発生するか、失敗時に期待した値が返るかを確認します。 |
| Library Checker公式ケース | 対象の問題ごとに全ケースの出力を公式の判定プログラムで検査し、提出プログラム全体の実行時間も記録します。 |
| 手元の性能測定（任意） | プレビューの生成時に測定レポートを指定すると、入力の規模、実行環境、実行時間の中央値などを表示します。 |
| ASan/UBSan・Coverage | 入力検査を有効にして実行したときの診断と、通常版の行・分岐カバレッジを示します。合格にはどちらも100%必要です。 |

失敗系やLibrary Checkerの結果が届いていない項目には「未測定」と表示します。Library Checker向けのVerifyが登録されていない場合は「無し」、記録後にソースが変わった場合は「ソース変更後は未検証」と表示します。失敗系の集計対象は[補足テストと品質集計の説明](ci_quality.md)で確認できます。

## 手元でページを確認する

Python 3.11以降、C++23に対応したGCC（`g++`）、Ruby 3.3、Bundler 2.6.9を用意します。原本を変更した場合は、先に[開発時の生成手順](development.md#最適化)で配布版と提出用コードを更新します。

```sh
python3 -m venv .competitive-verifier/cache/pages-venv
.competitive-verifier/cache/pages-venv/bin/python -m pip install -r .competitive-verifier/requirements.txt
python3 Scripts/ci_contracts.py --compiler g++ --output .competitive-verifier/build/contracts
python3 Scripts/generate_release_variants.py
.competitive-verifier/cache/pages-venv/bin/python Scripts/build_library_pages.py \
  --report .competitive-verifier/build/contracts \
  --output .competitive-verifier/build/pages --baseurl '' --render
python3 -m http.server 8000 --bind 127.0.0.1 --directory .competitive-verifier/build/pages/site
```

ブラウザで `http://127.0.0.1:8000/` を開きます。`--render` を省くと、Jekyll用のMarkdownだけを生成します。プレビューにはGitで未追跡のライブラリも含まれます。作業中のリポジトリのインデックスやオブジェクトデータベースは変更しません。生成中に入力ファイルが変わった場合は、再度ページを生成してください。

手元での測定結果をプレビューに載せるには、[性能の測定手順](performance_measurement.md)で作成したレポートの保存先を `--report` で指定します。

## Library Checkerの公式テストケースを使う

公式データは [Verify/ci/library_checker.json](../Verify/ci/library_checker.json) の `revision` で指定した版を取得します。次はUnionfindの公式テストケースを使う例です。

```sh
python3 Scripts/ci_library_checker.py --id dynamic_union_find \
  --cache /tmp/library-checker-cache --output /tmp/library-checker-result
```

`--all` でLibrary Checkerの全件を、`--base origin/main` で変更の影響を受けるものを選べます。実行を分割する場合は `--shard-index` と `--shard-count` を指定します。

問題のソースコード、入力生成器、判定プログラム、生成したデータ、実際の出力、実行ログは外部キャッシュに置きます。これらはリポジトリ、公開ページ、CIの成果物には含めません。取得元のライセンス文書を保持し、Apache-2.0など元の提供条件をそのまま適用します。

ページには、対象ソース、提出コード全文、公式リポジトリのコミット、判定プログラム、テストケース一式を識別するハッシュと、ケース数、判定結果、実行条件、実行時間を渡します。正解が複数ある構成問題なども公式の判定プログラムで検査します。

## PRと公開

配布ソースの生成では、プリプロセッサの条件を評価して対象外CPUの専用経路を取り除きます。SIMD実装を追加する際は、対象CPUを識別する処理系のマクロでヘッダー・実装・呼び出しを囲みます。独自のマクロで分岐を共有する場合は、[生成スクリプト](../Scripts/generate_variants.py)の `SIMD_KERNEL_GUARDS` に登録します。

`main` 向けのPRでは、変更の影響を受けるコードに対して正常系と失敗系のテスト、Sanitizerによる検査、カバレッジの測定を行います。Library Checkerでは、対象となった各問題の公式ケースをすべて実行します。処理は8分割し、1ケースあたりの実行時間を30秒に制限します。最大規模の入力や特定の構造を持つ入力を使うテストでは、制限時間は1ケース60秒です。これらのテスト結果は `stress-cases` に、ページ一式は `library-pages-preview` に保存します。

PRを`main`に取り込むと、closeイベントで取り込み後のコミットから公開版を生成します。同じPRの同じheadで直前に実行したCIの成果物を使い、ソースのSHAを改めて照合します。GitHub APIの関連PR一覧が空の場合は、Verifyの実行名に含まれるPR番号とheadのリポジトリ・ブランチ・SHAで照合します。成果物が見つからない場合は「未実施」とし、過去の成功で補いません。

生成後に起動する公開ワークフローでは、公開用アーカイブの準備とデプロイを別ジョブで実行します。準備ジョブは同じ生成回の検証記録とアーカイブを取得します。生成したアーカイブと準備済みのアーカイブは、それぞれ14日間保存します。数件のPRを続けてマージしても、デプロイは順番を待ち、開始時に生成元が現在の `main` と一致する場合にだけ公開します。デプロイだけ失敗した場合は、Actionsの「Re-run failed jobs」で準備済みのアーカイブを使えます。

初回はGitHubの **Settings → Pages → Build and deployment → Source → GitHub Actions** を選びます。`github-pages`環境の公開許可ブランチは`main`です。未設定のため `Library pages` が失敗した場合は、設定後に同じ実行を再実行します。公開先は[GitHub Pages](https://reinsirk.github.io/sirkit-cpp-library/)です。開発中の未コミット変更を`--production`で公開版扱いにはできません。

「ソースコードとサイトのライセンス」には、C++ライブラリの提供条件と、サイトのレイアウトやテーマに適用されるライセンスを掲載します。competitive-verifierのレイアウト・CSS・JavaScriptにはMITライセンス、JekyllのMinimalテーマには[CC0 1.0](https://github.com/pages-themes/minimal/blob/master/LICENSE)が適用されます。

competitive-verifierの[ライセンス原文](https://github.com/competitive-verifier/competitive-verifier/blob/d6bfe076aa6ae891f93588d470c7886ad6208bd9/LICENSE)と[第三者ライセンス表示](https://github.com/competitive-verifier/competitive-verifier/blob/d6bfe076aa6ae891f93588d470c7886ad6208bd9/3rd-party-license.txt)は、生成時に4.2.2の固定コミットから取得し、サイトに同梱します。リポジトリには保存しません。取得に失敗した場合やSHA-256が一致しない場合は生成を停止します。取得先・コミット・SHA-256はサイトの`licenses/sources.json`に記録します。
