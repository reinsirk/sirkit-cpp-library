// SPDX-License-Identifier: CC0-1.0
// 参考（線形領域での分割復元）: https://doi.org/10.1145/360825.360861
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/edit_distance.md
//
// API一覧
// edit_distance(a,b): 1文字の挿入・削除・置換を各1回とした最小編集回数。O(n*m+1)時間・O(min(n,m)+1)領域。
// edit_distance_at_most(a,b,k): 距離がk以下ならその値、超えるならnullopt。
// k<max(n,m)のとき O((max(n,m)+1)*min(2*k+1,min(n,m)+1))時間・O(min(k,min(n,m))+1)領域。
