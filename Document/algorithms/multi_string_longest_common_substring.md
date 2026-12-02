# 複数の文字列で共通する最長部分文字列

各文字列の接尾辞を一つの接尾辞配列で並べます。一定の部分文字列から始まる接尾辞は辞書順で連続し、その範囲に全入力の接尾辞があれば、その部分文字列は全入力に現れます。窓内の共通接頭辞長は隣り合うLCPの最小値で求まります。

## 計算量

発生元の種類数を数えながら両端を一方向に動かし、最小LCPを単調キューで管理します。各位置を定数回しか処理せず、SA-ISの構築と合わせて総長N・本数kにO(N+k+1)時間です。

[参考資料](https://chachabai.github.io/string/LinearSuffixArrayConstructionbyAlmostPureInduced-Sorting.pdf)

[ライブラリの使い方](../multi_string_longest_common_substring.md)
