# 二項係数ライブラリの選び方

各ファイルは単独で貼り付けられます。Mintを使う場合はAtCoder Libraryのmodintなどを用意してください。

3クラスとも `factorial(n)` で階乗を、`P(n,k)` で順列数を取得できます。
逆階乗は `has_inverse_factorial(n)` が `true` のときに `inverse_factorial(n)` で取得します。
たとえば法7では `factorial(4)` は3、`inverse_factorial(4)` は5です。7!には逆元がありません。

| ファイル | API・用途 |
| --- | --- |
| [Binomial_Mod.cpp](Binomial_Mod.cpp) | `BinomialMod`：法1〜UINT32_MAX、整数を返す |
| [ModInt_Binomial.cpp](ModInt_Binomial.cpp) | `ModIntBinomial<Mint>`：素数・合成数の法、Mintを返す |
| [Prime_Binomial.cpp](Prime_Binomial.cpp) | `PrimeBinomial<Mint>`：素数の法専用、Mintを返す |

全機能版は[Combination_Mod.cpp](../Combination_Mod.cpp)、素数専用版は[Combination_AtCoderMod.cpp](../Combination_AtCoderMod.cpp)からも使えます。
引数・戻り値・計算量は[各クラスのマニュアル](../../Document/binomial_coefficient.md)を、計算方法は[アルゴリズム解説](../../Document/algorithms/binomial_coefficient.md)を参照してください。
使用例は[整数版](../../Examples/combination_integer_example.cpp)・[任意法Mint版](../../Examples/combination_modint_example.cpp)・[素数専用版](../../Examples/combination_prime_example.cpp)にあります。

## 前計算と上限

既定では最大500万まで前計算します。必要な範囲をコンストラクターの`max_n`で指定してください。
任意法版では`BinomialOptions.table_limit`でテーブルの最大添字を、`max_multiplicative_steps`で1回の照会に使う積の計算回数の上限を指定します。素数専用版の指定は `max_n` と `max_steps` です。
`max_n=0`は構築時の前計算を抑えます。任意法版で照会時に表が自動で広がるのも止めるには、`table_limit=0`を併用してください。
動的なMintの法を変えた場合は計算器を作り直します。

現在の提出コード・検証範囲・判定は[Verify一覧](../../Verify/current/README.md)と[manifest](../../Verify/current/manifest.json)を参照してください。

## 編集と生成

編集元は`components/`です。リポジトリ直下で`python3 Scripts/generate_combination.py`を実行すると、共通部品から全機能版・用途別版を生成します。`--check`で同期状態を確認できます。
利用時に `components/` や生成スクリプトは不要です。現行の本体・部品・生成スクリプトのライセンスはCC0-1.0です。
