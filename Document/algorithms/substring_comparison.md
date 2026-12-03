# 部分文字列の一致・辞書順比較

接尾辞を辞書順に並べると、二つの接尾辞の共通接頭辞長は、その間にある隣接LCPの最小値です。同じ接頭辞から始まる接尾辞が連続するためで、区間の最小値より長い接頭辞を両端だけが共有することはありません。

## 計算量

隣接LCPの範囲最小を前処理すると共通長をO(1)で得られます。比較する区間がそこまでに尽きるなら短い区間が先で、尽きないなら接尾辞順が区間の勝敗です。

[参考資料](https://chachabai.github.io/string/LinearSuffixArrayConstructionbyAlmostPureInduced-Sorting.pdf)

[ライブラリの使い方](../substring_comparison.md)
