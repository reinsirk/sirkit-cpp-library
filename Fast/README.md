# 速度優先ライブラリ

競技プログラミングの提出向けです。`SKIP_RUNTIME_CHECKS` の対象となる入力検査を生成時に省いています。一部の実装ではメモリの解放も省きます。通常版との速度差はライブラリ・入力・処理系によって変わります。

共通・GCC・Clang・MSVCの配布物をGitHub Releasesから取得できます。ファイル単位で取得する場合はライブラリページで版を選びます。[GitHub Releases](https://github.com/reinsirk/sirkit-cpp-library/releases) · [ライブラリページ](https://reinsirk.github.io/sirkit-cpp-library/)

Fastのソースは通常版と専用の生成規則から作ります。解放を省く領域や利用条件は各ソースの冒頭に記載しています。

マクロが後続のコードに効くテンプレート、残る検査、ライブラリごとのメモリ管理については[配布版の説明](../Document/fast_variants.md)を参照してください。
