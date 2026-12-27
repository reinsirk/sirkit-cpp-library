# 開発とVerify

開発には `dev` ブランチを使い、まとまった変更をGitHubのPRで `main` に取り込みます。変更をコミットした後、手動でプッシュしてPRを作成します。

[GitHub Releases](https://github.com/reinsirk/sirkit-cpp-library/releases)で配布するZIP、その内容を記録したマニフェスト、配布時の検査結果は、リポジトリの管理対象外です。通常の変更では配布用のZIPを作り直す必要はありません。ライブラリ本体、使用例、Verifyなどの生成物が原本と一致することは毎回確認します。

## 最適化

[Verify状況の一覧](../Verify/current/status.md)から対象を選びます。Library Checker向けのコードは、ライブラリ本体に加えて `main` 関数や入出力も最適化し、本体と提出プログラム全体の性能を別々に測ります。その他の提出先では、提出コードで正しさを確認し、高速化の対象はライブラリ本体に限ります。

ライブラリの原本を変更したら、次の順に提出用コードと配布版を生成します。

```sh
python3 Scripts/prepare_verify.py
python3 Scripts/generate_fast_sources.py
python3 Scripts/generate_variants.py
python3 Scripts/prepare_variant_verify.py
```

通常は共通の高速入出力を使います。独自の入出力を使うと速くなる場合は、`Verify/current/groups/*.json` のうち該当するLibrary Checkerの項目に `allow_custom_io: true` を指定できます。変更は `main` 関数全体で追跡します。

yukicoder、AtCoder、AOJでは、ライブラリのAPIを直接呼び出し、問題の制約を満たすために必要な処理を記述します。yukicoderとAtCoderの対話問題では `interactive_transcript: true` を指定します。問い合わせのたびに出力をフラッシュし、そのプログラムで対話を再現できる応答例を用意してください。

提出用のコードでは `SKIP_RUNTIME_CHECKS` を定義します。実行時の `assert` を含む場合は `NDEBUG` も定義します。提出先ごとに `gcc_optimization` で、測定結果に基づいて選んだ `O2`、`O3`、`O3,unroll-loops` のいずれかを指定できます。この最適化指示はClangには適用しません。手元で入力検査を有効にして検証するときは、`assert` も有効にします。

## 手元での検証とCI

C++の整形は原則として clang-format 21 とリポジトリの `.clang-format` に従います。波括弧や参照の書式は [template.cpp](../template.cpp) で確認できます。編集したソースを指定してください。

```sh
clang-format-21 -i template.cpp
```

生成済みの配布版、Verify提出ソース、同梱した外部コードは `.clang-format-ignore` で除外します。

Pythonのテストを実行する前に、[前節の手順](#最適化)で配布版と提出用コードを生成します。Pythonの仮想環境を有効にし、初回はテストに必要なパッケージをインストールします。

```sh
python3 -m pip install -r .competitive-verifier/requirements.txt
python3 -m unittest discover -s Scripts/tests -p 'test_*.py'
python3 Scripts/ci_verify.py --id z_algorithm --compiler g++
python3 Scripts/ci_verify.py --base origin/main --list
```

`--id` で実行するVerifyを個別に指定できます。`--base` を使うと、指定した版からの変更の影響を受けるVerifyを選べます。対象の一覧だけを見るには `--list` を、全件を実行するには `--all` を指定します。

入力検査を有効にした場合と無効にした場合の両方で、手元の入出力例を照合します。Clangで標準C++による代替実装も確認するには `--compiler clang++ --fallback` を付けます。

[Verifyのワークフロー](../.github/workflows/verify.yml)は、`main` 向けのPRを作成・更新したときに起動します。`dev` や `main` にプッシュしただけでは起動しません。

生成物、Pythonのテスト、READMEの集計は毎回確認します。Verifyは変更の影響を受けるものを選びます。提出コードの共通生成処理などが変わった場合は全件が対象です。GCCとClangのそれぞれで、通常の実装と標準C++による代替実装を、入力検査を有効にした場合と無効にした場合の両方で確認します。該当するコードがないジョブは「対象なし」と表示し、検証済みの件数には含めません。

READMEのCIバッジは `main` 向けPRの検証結果を示します。PRごとの結果はChecksの `Verify result` で、コンパイラごとの件数と成否はActionsのSummaryで確認できます。詳しい結果を収めたJSONは、Actionsの成果物として14日間保存されます。`main` のブランチ保護ルールで `Verify result` を必須にすると、検査に失敗したPRのマージを防げます。オンラインでの提出と判定は別途行います。

CIではASan/UBSanによる検査、カバレッジの測定、通常版のコーディング規約の検査も行います。[CIの品質検査](ci_quality.md)では対象、結果の読み方、手元での実行方法を説明しています。実行時間を比べる場合は[性能の測定手順](performance_measurement.md)を参照してください。

## 手動提出と判定の取り込み

提出先はLibrary Checker、yukicoder、AtCoder、AOJの順に選びます。検証に使う問題を変更した場合は、以前の問題と判定を参考記録として残し、新しい問題で改めてACを確認します。説明コメントだけを変更した8件の再提出免除は、[提出方針](../Verify/current/submission_policy.json)に記録したSHA-256と一致するソースに限ります。実装を変更した場合は再提出が必要です。

提出用コードを生成し、提出が必要なものを1つのフォルダにまとめます。

```sh
python3 Scripts/prepare_verify.py
python3 Scripts/update_verify_status.py --organize-submissions
```

`.sirkit-local/to-submit/README.md` から問題と提出用コードを開き、冒頭に `// Verify-SHA256:` があるファイルを提出します。1件だけ取り出す場合は、次のようにVerifyのIDを指定して標準出力に書き出せます。

```sh
python3 Scripts/prepare_verify.py --stamp z_algorithm
```

提出の照合に使うSHA-256は、ハッシュ自体と過去の提出URLの注記を除いて計算します。過去の提出URLの有無でファイルの内容が異なっても、冒頭のハッシュは同じです。

ACを得たら、提出したコードと手元で生成したコードを照合し、結果を記録します。次はLibrary Checkerの例です。`提出番号` は実際の番号に置き換えてください。

```sh
python3 Scripts/record_library_checker_submission.py \
  --id z_algorithm --url https://judge.yosupo.jp/submission/提出番号
# 表示を確認した後、同じ指定に --write を付けて保存する
python3 Scripts/update_verify_status.py --organize-submissions
```

`record_library_checker_submission.py` は公開APIを使うため、ログイン情報は不要です。既定では照合のみを行います。`--write` を指定すると、以前の記録を履歴に残して新しい判定を保存します。提出先、提出コード、判定のいずれかを確認できない場合は保存しません。

READMEの「現行AC」は、現行の提出用コードと保存済みの判定記録を照合し、ACを確認できた件数です。過去のAC、変更後の要再提出、未提出、ローカル補足を区別します。集計が最新かどうかは `python3 Scripts/update_verify_status.py --check` で確認できます。
