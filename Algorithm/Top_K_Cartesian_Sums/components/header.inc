// SPDX-License-Identifier: CC0-1.0
// 参考（部分集合の末尾の変更）: https://chaoxu.prof/posts/2017-04-20-list-the-smallest-k-subset-sums.html
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/top_k_cartesian_sums.md
//
// API一覧
// top_k_cartesian_sums(groups,k,order): 各組から1個ずつ選んだ和を先頭からk個返す。空の組があれば空列。
// top_k_subset_sums(values,k,order): 空集合を含む部分集合の和を先頭からk個返す。負数と0も可。
// orderはCartesianSumOrder::largest（既定、大きい順）かsmallest（小さい順）。同値も添字で区別。
// k=0なら空列。k通り未満なら全件。組が0個または要素が0個のとき、k>0なら空の選び方の和{0}。
// 入出力はint64_t。返す和が範囲外ならoverflow_error。総要素数S、返す個数rで最悪O(S+r+1)時間、O(r+1)追加領域。
