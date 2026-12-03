# 区間対応付き Union Findの仕組み

$(a+i,b+i)$ を全て結合する操作を、同じ長さの二ブロックを対応付ける操作として考えます。長さ $2^k$ のブロックの開始位置を、段 $k$ の Union Find に登録します。ある段で二ブロックが新しく結合されたときだけ、左右それぞれの半分にも対応を伝えます。一度同じ成分に入ったブロックの対応は、すでに下の段へ伝わっています。

任意の長さの区間は、最大の 2 のべき乗を長さとする先頭と末尾の二ブロックで覆えます。重なりの結合は二度目には変化を起こしません。区間長の上限が $K$ のとき、各段で成功する結合は開始位置数以下なので合計 $O(n\log(K+2))$ 回です。操作数 $Q$ の起点と加え、$O((n\log(K+2)+Q)\alpha(n+1))$ 時間で処理できます。

[AC LibraryのDisjoint Set Union](https://atcoder.github.io/ac-library/production/document_ja/dsu.html)

[ライブラリの使い方](../range_parallel_union_find.md)
