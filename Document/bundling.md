# 選択したライブラリを一つにまとめる

`Scripts/bundle_libraries.py`はライブラリを指定した順に連結し、共有部品の重複を省きます。main・入出力・外部ヘッダーは追加しません。完全版ZIPから実行するか、Gitから取得した場合は先に `python3 Scripts/generate_release_variants.py` を実行します。

```sh
python3 Scripts/bundle_libraries.py --profile normal \
  --library Math/NTT.cpp --library Math/Formal_Power_Series.cpp \
  --output submission_libraries.cpp --report bundle_report.json
```

## 提出サイズを抑える

次の例では、多項式微分作用素のコードから説明コメントと余分な空白を取り除きます。改行をCRLFで数えて128 KiBに収まる場合だけ書き出します。

```sh
python3 Scripts/bundle_libraries.py --compact --limit-kib 128 \
  --library Math/Polynomial_Differential_Operator.cpp --output compact.cpp
```

出力するJSONの `crlf_bytes` はライブラリ部分のバイト数です。自分の解答と入出力を追記する分も上限から引いてください。例えば8 KiBを確保する場合は `--limit-kib 120` と指定します。

`--compact` は文字列や出典URL、SPDX表記を残します。行継続や `__LINE__` を含むコードには使えません。マクロで引数を文字列化すると空白の違いが結果に出ることがあるため、短縮後のコードでも動作を確認してください。

## オプション

| 指定 | 動作 |
| --- | --- |
| `--profile` | 原本の `normal`、配布用の通常版の `portable`・`gcc`・`clang`・`msvc`、または同名に `fast-` を付けた速度優先版を選ぶ。前提は[配布版の説明](fast_variants.md)を参照。 |
| `--library` | 通常版ライブラリの正規パスを繰り返し指定する。`template.cpp` は対象外。 |
| `--output` / `--report` | 結合先 / 変更前後のバイト数・SHA-256・省略部品を記録するJSON。 |
| `--no-deduplicate` | 重複省略を行わず結合する。 |
| `--compact` | 説明コメントと余分な空白を省く。 |
| `--limit-kib` | CRLF換算の上限を正の整数で指定する。`--allow-oversize` との併用は不可。 |
| `--allow-oversize` | 既定の512 KiB上限を解除する。 |

## 出力と制約

現行のmanifestに記録したSHA-256とソースのSHA-256を照合し、ライセンス・出典・API説明に続けてC++本文を出力します。標準ヘッダーと条件分岐は残します。`#line`で元の位置を示すため、診断や`__FILE__`・`__LINE__`は元のソースに対応します。Mintなど利用側で用意する型は、結合したコードより前に定義してください。

同じガード・同じ本文のSIRKIT_*_DEFINED部品で、先行部品が確実に定義済みとなる場合だけ重複を省きます。未知の条件・別本文・外側のelseなどがある部品は保持します。undefやmacroのpush/pop・動的pragma・token pasteも考慮し、安全に判断できない省略を無効にします。

独自ファイルやmacroによるinclude、既存の#line、digraphディレクティブ、raw stringと物理行継続を併用するソースは扱いません。標準・明示されたコンパイラ用ヘッダー以外の依存は拒否し、ACLヘッダーを展開する機能もありません。C++23の空白を挟む行継続は考慮します。

上限（既定では512 KiB）を超える場合は終了コード2で、既存の出力を保持します。manifestのソースやテンプレートへの上書きも拒否します。結合後は使うコンパイラ設定でコンパイルしてください。
