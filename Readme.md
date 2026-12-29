# sirkit-cpp-library

[![ライセンス CC0 1.0](https://img.shields.io/badge/license-CC0%201.0-blue)](#license)
[![最新リリース](https://img.shields.io/github/v/release/reinsirk/sirkit-cpp-library?display_name=tag&sort=date)](https://github.com/reinsirk/sirkit-cpp-library/releases/latest)
[![main向けPRのCI](https://github.com/reinsirk/sirkit-cpp-library/actions/workflows/verify.yml/badge.svg?event=pull_request)](https://github.com/reinsirk/sirkit-cpp-library/actions/workflows/verify.yml?query=event%3Apull_request)

競技プログラミング向けのC++ライブラリ集です。

[ライブラリページ](https://reinsirk.github.io/sirkit-cpp-library/)でライブラリを検索し、API、使用例、ソースコード、テスト結果を確認できます。

- [ライブラリの探し方とページの生成・公開手順](Document/library_pages.md)
- [ライブラリ本体と提出プログラムの性能測定手順](Document/performance_measurement.md)
- [CIの検査項目と合格条件](Document/ci_quality.md)

CIバッジは、Verify、ASan/UBSan、カバレッジ、通常版のコーディング規約の検査などの結果を示します。検証件数とカバレッジ率はGitHubのChecksやActionsのSummaryで確認できます。下の表にオンライン判定の結果をまとめています。

<!-- VERIFY_STATUS:START -->
[Verify状況の一覧](Verify/current/status.md)（通常版の現行ソースと保存した判定を照合）

| 提出先 | 対象 | 現行AC | 現行未照合 | 旧テストAC | 未提出 | 非AC |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Library Checker | 343 | 343 | 0 | 0 | 0 | 0 |
| AOJ | 16 | 16 | 0 | 0 | 0 | 0 |
| Yukicoder | 110 | 110 | 0 | 0 | 0 | 0 |
| AtCoder | 386 | 369 | 17 | 0 | 0 | 0 |

説明変更のみの再提出免除: 0件、移行前の参考検証: 17件。いずれも再提出対象から除き、現行ACへの新規照合とは区別します。

ローカル補足: 73件。過去のAC・ローカル結果は現行ACと区別します。
<!-- VERIFY_STATUS:END -->

各ソースファイルの冒頭に、公開APIの引数、戻り値、計算量、利用条件をまとめています。詳しい説明はAPI一覧の上にあるリンクから開けます。

公開APIは `sirkit` 名前空間にあります。例えば、セグメント木は `sirkit::SegmentTree`、共通の無限大定数は `sirkit::kInf` と書きます。ライブラリのコードの後に `using namespace sirkit;` と書けば、`sirkit::` を省略できます。

AtCoder Libraryと一緒に使う場合は、[名前の衝突を避ける方法とAPIの対応表](Document/acl_coexistence.md)を参照してください。

## ライブラリの配置とVerify

| フォルダ | 内容 |
| --- | --- |
| [Graph](Graph/README.md) | 最短路・木・連結性・マッチング・フロー |
| [DataStructure](DataStructure/README.md) | 区間集計・動的列・ヒープ・Union-Find・ハッシュ表 |
| [Math](Math/README.md) | 分数・数論・畳み込み・多項式・線形代数 |
| [String](String/README.md) | ハッシュ・接尾辞・文字列照合・オートマトン |
| [Geometry](Geometry/README.md) | 点・直線／線分・多角形・円・最近点対・偏角ソート |
| [Algorithm](Algorithm/README.md) | LIS・Radix Sort・組合せ列挙・行列変換・Mo |
| [Auto](Auto/README.md) | 愚直解からのアルゴリズム推定・合成 |
| [Internal](Internal/README.md) | 内部用の軽量ハッシュ表 |
| [ライブラリの使い方](Document/README.md) | API・計算量・利用条件 |

[最長増加部分列](Document/lis.md) は `Algorithm/LIS.cpp` に長さ・復元・個数・各位置の候補をまとめています。区間版や巻き戻し版も同じページから選べます。
[ナップサック](Document/knapsack.md)、[部分和](Document/subset_sum.md)、[累積和](Document/prefix_sum.md)、[Moのアルゴリズム](Document/mo.md)、[編集距離](Document/edit_distance.md)、[床関数の和](Document/floor_sum.md) も、各ページから基本操作と派生版を探せます。

[Verify/current](Verify/current/README.md)には、現行版の検証に使う問題とその選定理由、ライブラリを含む提出コード、手元でのテスト結果をまとめています。提出時の速度を測るため、提出コードの先頭で `SKIP_RUNTIME_CHECKS` を定義しています。`Verify/*.md` には過去の提出記録を残しています。

Library Checker向けのコードは `main` 関数と入出力も含めて最適化し、変更後に再提出します。ライブラリ本体とプログラム全体の速度は別々に比較します。開発は `dev` で行い、PRを通じて `main` に反映します。[開発とVerify](Document/development.md)では、CIでの検査、手動での提出、READMEへの結果の反映について説明しています。

各ライブラリの使用例は [Examples](Examples) にあります。二項係数のテーブルの上限などは、[二項係数の設定方法](Math/Combination/README.md)で確認できます。

[通常版](Variants/README.md)と競技プログラミングの提出に向けた[速度優先版](Fast/README.md)があります。どちらもコンパイラ共通版と、GCC・Clang・MSVCの各専用版を用意しています。各版の利用条件と生成方法は[配布版の説明](Document/fast_variants.md)を参照してください。

配布用のZIPは[GitHub Releases](https://github.com/reinsirk/sirkit-cpp-library/releases)からダウンロードできます。

[連結ツール](Document/bundling.md)で必要なライブラリを読みやすい形で一つにまとめ、提出コードの容量を確認できます。

通常版で一部の入力検査を省くには、ライブラリのコードを貼り付ける前に次のマクロを定義します。

```cpp
#define SKIP_RUNTIME_CHECKS
```

## 開発支援

実装・最適化・検証・ドキュメントの整備にCodexとClaudeを利用しています。

## License

My original contributions to this repository are dedicated to the public domain under [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/).

Known third-party sources include CC0-1.0 code and the SplitMix64 finalizer. SplitMix64 is provided under its author's public-domain dedication and unconditional permission, a declaration distinct from CC0-1.0; see its [original notice](LICENSES/LicenseRef-SplitMix64-Public-Domain.txt).

The original public domain dedications and license terms remain applicable to those third-party works. I do not claim ownership of or purport to waive any rights held by third parties.

Bundled ACL code used by verification and examples is covered by [ACL's CC0 1.0 dedication](Verify/current/vendor/ACL_LICENSE).

Third-party source URLs are recorded in the corresponding source files, including for CC0-1.0 and public-domain code.

All code is provided without warranty, to the extent permitted by applicable law.
