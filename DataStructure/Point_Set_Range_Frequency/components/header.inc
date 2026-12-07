// SPDX-License-Identifier: CC0-1.0 AND LicenseRef-SplitMix64-Public-Domain
// SplitMix64部分の提供条件は同梱HashMapの原本を参照。
// 参考（値別の操作列）: https://judge.yosupo.jp/submission/393918
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/point_set_range_frequency.md
//
// API一覧
// PointSetRangeFrequency: std::vectorを渡して要素型を推論できる。
// PointSetRangeFrequency<T>(values): 整数列で初期化する。O(n log(n+1))時間、O(n)領域。
// size(): 要素数を返す。O(1)。
// get(i): 添字iの値を返す。O(1)。
// set(i,value): 添字iの値を置き換える。O(log(n+1))。
// count(l,r,value): 半開区間[l,r)でのvalueの出現回数を返す。O(log(n+1))。
// 添字は0始まり。初期列にない値も指定できる。空区間の答えは0。
// PointSetRangeFrequencyOperation<T>::set(i,value) / count(l,r,value): 一括処理の点代入と照会。
// point_set_range_frequencies<T>(values,operations): すべての照会結果を入力順に返す。
// n+2q<=UINT32_MAX-2。期待O((n+q+1) log(n+2))時間、O(n+q+1)領域。添字と区間はオンライン版と同じ。
