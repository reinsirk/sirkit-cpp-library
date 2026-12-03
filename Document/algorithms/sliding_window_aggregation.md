# Sliding Window Aggregationの仕組み

キューを先頭側と末尾側の二つのスタックに分けます。それぞれのスタックに、上までの要素を列順に結合した値を保存します。先頭側と末尾側の集約をこの順で結合すれば、キュー全体の積になります。二つのスタックの向きは逆なので、集約の引数順も区別し、非可換な演算にも対応します。

先頭側が空になったら、末尾側のスタックからすべて取り出して逆順に積み直します。どの要素も挿入後に末尾側から先頭側へ高々一回しか移らず、移す費用を各要素の挿入に割り当てられます。このため挿入と削除は一回当たり償却 $O(1)$ で、照会は二つの値を読むため常に $O(1)$ です。

[参考実装のSliding Window Aggregation](https://nyaannyaan.github.io/library/data-structure/slide-window-aggregation.hpp)

[ライブラリの使い方](../sliding_window_aggregation.md)
