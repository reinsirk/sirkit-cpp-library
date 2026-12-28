// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/persistent_li_chao_tree.md
//
// API一覧
// PersistentLiChaoTree<T>(coordinates): 照会するx座標を登録。重複はまとめる。Tは符号付き整数。
// Version{}: 直線を含まない初期版。各版は作成した木で使う。
// add_line(version,line): 直線を追加した版を作る。元の版も使える。償却O(log(n+1))時間・追加領域。
// add_segment(version,l,r,line): l<=x<rに直線を追加した版。l<=r。償却O(log²(n+1))時間・追加領域。
// get(version,x): xでの最小値をO(log(n+1))で返す。登録外のx、または有効な直線がない場合はnullopt。
// node_count(): 空き領域を除く保存済みの節点数。O(1)時間。
// snapshot(version): 指定した版だけを独立した木に移し、木と新しい版の組を返す。O(n+1)時間・領域。
// 元の木と各版はそのまま使える。過去の版が不要なら、返った木と版で置き換えられる。
// Line{slope,intercept}: y=slope*x+intercept。計算途中もTに収まること。nは登録した異なる座標数。
// 構築は入力数をmとして8/16/32/64ビット整数ならO(m+1)時間、その他はO(1+m log(m+1))時間。O(m+1)領域。
// コピーは座標・版ごとの情報を複製し、作成済みの節点を共有する。コピー後の更新は互いに独立。
