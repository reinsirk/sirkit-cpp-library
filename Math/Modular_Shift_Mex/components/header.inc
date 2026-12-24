// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/modular_shift_mex.md
// 参考（円環上の連続区間と床関数和による差分）: https://atcoder.jp/contests/abc465/editorial/22561
//
// API一覧
// ModularShiftMex(count, modulus, step, start=0) は空集合を作る。count と法 m=modulus は uint32_t、step と start は負の値も扱う int64_t。
// insert(value) と erase(value) は [0,m) の値を追加・削除し、集合が変われば true を返す。重複は保持しない。
// sum() は k=0,...,count-1 で集合の全要素を start+step*k だけ法 m でずらしたときの mex の総和を uint64_t で正確に返す。
// mex_at(k) は時刻 k の mex を返す。k は count 以上も含む任意の uint32_t。
// contains(value) はずらす前の集合に value があれば true を返す。
// 直線上の占有区間数を r とする。追加・削除は O(log(r+2)+log(m+1)) 時間、mex_at と contains は O(log(r+2)) 時間。
// 初期化、sum、size（要素数）、empty（空判定）は O(1) 時間。clear（空集合に戻す）とコピー構築は O(r+1) 時間。領域は O(r+1)。
// 移動元は同じ設定の空集合。自己代入では内容を保つ。法0は std::invalid_argument、範囲外の値は std::out_of_range。
