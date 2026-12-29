# その他のアルゴリズム

各ライブラリは必要な標準ヘッダーを含み、単独で貼り付けられます。

## 最長増加部分列（LIS）

[LIS.cpp](LIS.cpp) で、列全体や各接頭辞のLIS長、各要素を末尾とするLIS長を求め、解を1つ復元できます。`count_lis` は個数を指定した法で数え、`lis_membership` は各添字を「どのLISにも含まれない」「一部に含まれる」「すべてに含まれる」に分類します。[LISの説明](../Document/lis.md)・[使用例](../Examples/lis_example.cpp)

`lis_candidates` の `idx[i]` は元の添字 `i` がLISの何番目に来るかを0始まりで表し、使えなければ `-1` です。`cand[j]` は位置 `j` に使える添字の一覧です。`idx` だけなら `lis_positions` を使えます。個数・所属・位置別の候補だけを扱う [LIS_Statistics.cpp](LIS_Statistics.cpp) もあります。

- 固定した整数列の区間ごとに狭義のLIS長を求めるなら [Static_Range_LIS.cpp](Static_Range_LIS.cpp) を使います。
- 添字の区間に加えて値の下限・上限も指定するなら [Rectangle_LIS.cpp](Rectangle_LIS.cpp) に問いをまとめて渡します。[二次元区間LISの使い方](../Document/rectangle_lis.md)
- 列の途中で挿入・削除・置換を繰り返すなら、[Dynamic_LIS.cpp](Dynamic_LIS.cpp) が各時点の列全体の狭義LIS長を保ちます。[編集と照会の例](../Document/dynamic_lis.md)
- 値を1つずつ変更しながら区間ごとに長さを調べるには [Capped_Range_LIS.cpp](Capped_Range_LIS.cpp) を使います。知りたい長さの上限を指定し、狭義増加と非減少を選べます。[上限の決め方](../Document/capped_range_lis.md)
- 各位置の値を整数の閉区間から選ぶなら [Interval_LIS.cpp](Interval_LIS.cpp) です。
- 取りうる値が少なく、1点を更新しながら区間ごとの広義のLIS長を求めるなら [Range_Nondecreasing_Subsequence.cpp](../DataStructure/Range_Nondecreasing_Subsequence.cpp) を使います。
- 末尾への追加・削除や指定した長さへの巻き戻しには [Rollback_LIS.cpp](Rollback_LIS.cpp) を使います。
- 重みの合計を最大にするには [Weighted_Monotone_Matching.cpp](Weighted_Monotone_Matching.cpp) に添字・値・重みの組を渡します。
- 増加してから減少する最長の山型部分列を復元するなら [Longest_Bitonic_Subsequence.cpp](Longest_Bitonic_Subsequence.cpp) です。

## 単調回帰

[Isotonic_Regression.cpp](Isotonic_Regression.cpp) は、入力順を保って値を直し、非減少列や非増加列を作ります。二乗誤差を最小にする PAVA は1個ずつ追加でき、絶対誤差の和を最小にする関数では最適な整数列も返します。[使い方](../Document/isotonic_regression.md)・[使用例](../Examples/isotonic_regression_example.cpp)

## ナップサック・部分和・区間の集計

- [Knapsack.cpp](Knapsack.cpp) は個数制限付きナップサックを解きます。0/1ナップサックには価値を添字にする方法と、重さと価値の候補を絞る方法も使えます。[重さと価値に応じた選び方](../Document/knapsack.md)
- [Subset_Sum.cpp](Subset_Sum.cpp) は非負整数列から指定した和を作る添字を復元します。44個以下なら負数を含む列でも、半分全列挙で上限以下の最大の和や選び方の数を求められます。[部分和の使い方](../Document/subset_sum.md)
- [Three_Sum.cpp](Three_Sum.cpp) は和が指定した値になる異なる3添字を探します。負数や同じ値を含む列にも使えます。[3SUMの使い方](../Document/three_sum.md)
- 非負整数の総和が小さく、作れる和をまとめて調べたいなら [Subset_Sum_Table.cpp](Subset_Sum_Table.cpp) を使います。[部分和表の使い方](../Document/subset_sum_table.md)
- [Prefix_Sum.cpp](Prefix_Sum.cpp) で1次元の区間和、多次元の領域和、いもす法による範囲加算を扱えます。[累積和の使い方](../Document/prefix_sum.md)
- [Mo.cpp](Mo.cpp) は配列の区間や盤面上の長方形の問い合わせを処理します。配列では点変更を扱う方法と、削除の代わりに巻き戻す方法も選べます。木のパスには別ファイルの [Tree_Mo.cpp](../Graph/Tree_Mo.cpp) を使います。[Mo法の使い方](../Document/mo.md)

## ファイルと検証

| ファイル | 対応する検証 |
| --- | --- |
| [Sorted_Matrix_Selection.cpp](Sorted_Matrix_Selection.cpp) | [億マス計算](../Verify/current/submissions/sorted_matrix_selection.cpp) |
| [Radix_Select.cpp](Radix_Select.cpp) | [中央値を求めよ](../Verify/current/submissions/radix_select.cpp) |
| [Small_Sort.cpp](Small_Sort.cpp) | [中央値を求めよ](../Verify/current/submissions/small_sort.cpp) |
| [Heap_Selection.cpp](Heap_Selection.cpp) | [D - Cake 123](../Verify/current/submissions/heap_selection.cpp) |
| [Extremum_Search.cpp](Extremum_Search.cpp) | [Freefall](../Verify/current/submissions/extremum_search.cpp) |
| [LIS.cpp](LIS.cpp) | [Longest Increasing Subsequence](../Verify/current/submissions/lis.cpp)<br>[ABC354 F - Useless for LIS](../Verify/current/submissions/lis_candidates.cpp) |
| [Dominance_Chain_Cover.cpp](Dominance_Chain_Cover.cpp) | [ABC457 G - Catch All Apples](../Verify/current/submissions/dominance_chain_cover.cpp) |
| [Radix_sort.cpp](Radix_sort.cpp) | [Counting Sort](../Verify/current/submissions/radix_sort.cpp) |
| [next_combination.cpp](next_combination.cpp) | [E - Modulo MST](../Verify/current/submissions/next_combination.cpp) |
| [rotate.cpp](rotate.cpp) | [B - Coloring Matrix](../Verify/current/submissions/matrix_rotate.cpp) |
| [Mo.cpp](Mo.cpp) | [Static Range Count Distinct](../Verify/current/submissions/mo.cpp)・[Point Set Range Frequency](../Verify/current/submissions/mo_updates.cpp) |
| [Mo_2D.cpp](Mo_2D.cpp) | [ABC278 E - Grid Filling](../Verify/current/submissions/mo_2d_grid_filling.cpp) |
| [Prefix_Pair_Mo.cpp](Prefix_Pair_Mo.cpp) | [ABC384 G - Abs Sum](../Verify/current/submissions/prefix_pair_mo.cpp) |
| [Prefix_Sum.cpp](Prefix_Sum.cpp) | [Static Range Sum](../Verify/current/submissions/prefix_sum.cpp) |
| [Prefix_Sum_ND.cpp](Prefix_Sum_ND.cpp) | [ABC106 D - AtCoder Express 2](../Verify/current/submissions/prefix_sum_2d.cpp)<br>[ABC366 D - Cuboid Sum Query](../Verify/current/submissions/prefix_sum_3d.cpp) |
| [Monge_Optimization.cpp](Monge_Optimization.cpp) | [凸・任意のmin-plus畳み込み](../Verify/current/submissions/min_plus_convex_arbitrary.cpp)・[凸・凸のmin-plus畳み込み](../Verify/current/submissions/min_plus_convex_convex.cpp) |
| [Offline_Distinct_Count.cpp](Offline_Distinct_Count.cpp) | [Static Range Count Distinct](../Verify/current/submissions/offline_distinct_count.cpp) |
| [Range_Inversions.cpp](Range_Inversions.cpp) | [Static Range Inversions Query](../Verify/current/submissions/static_range_inversions_query.cpp) |
| [Subset_Sum.cpp](Subset_Sum.cpp) | [D - Flip and Adjust](../Verify/current/submissions/subset_sum_cards.cpp) |
| [Three_Sum.cpp](Three_Sum.cpp) | [B03 - Supermarket 1](../Verify/current/submissions/three_sum_tessoku_b03.cpp) |
| [Subset_Sum_Table.cpp](Subset_Sum_Table.cpp) | [A - コンテスト](../Verify/current/submissions/subset_sum_table_count.cpp)<br>[B18 - Subset Sum with Restoration](../Verify/current/submissions/subset_sum_table_restore.cpp) |
| [Knapsack.cpp](Knapsack.cpp) | [D - Knapsack 1](../Verify/current/submissions/knapsack_01.cpp)・[D - Choosing Souvenirs](../Verify/current/submissions/knapsack_bounded_exact.cpp) |
| [Range_Knapsack.cpp](Range_Knapsack.cpp) | [ABC426 G - Range Knapsack Query](../Verify/current/submissions/range_knapsack.cpp) |
| [Range_Threshold_Pairing.cpp](Range_Threshold_Pairing.cpp) | [ABC388 G - Simultaneous Kagamimochi 2](../Verify/current/submissions/range_threshold_pairing.cpp) |
| [Extrema_Partition.cpp](Extrema_Partition.cpp) | [ABC480 G - Zonal Score Minimization](../Verify/current/submissions/extrema_partition.cpp) |
| [Grid_List_Colorings.cpp](Grid_List_Colorings.cpp) | [ABC379 G - Count Grid 3-coloring](../Verify/current/submissions/grid_list_colorings.cpp) |
| [Segment_Tree_Divide_Conquer.cpp](Segment_Tree_Divide_Conquer.cpp) | [Dynamic Graph Vertex Add Component Sum](../Verify/current/submissions/segment_tree_divide_conquer.cpp) |
| [Static_Range_LIS.cpp](Static_Range_LIS.cpp) | [Static Range LIS Query](../Verify/current/submissions/static_range_lis_query.cpp) |
| [LIS_Point_Replacements.cpp](LIS_Point_Replacements.cpp) | [ABC360 G - Suitable Edit for LIS](../Verify/current/submissions/lis_point_replacements.cpp) |
| [Rectangle_LIS.cpp](Rectangle_LIS.cpp) | [Static Range LIS Query](../Verify/current/submissions/rectangle_lis_static.cpp)・[F - Prefix LIS Query](../Verify/current/submissions/rectangle_lis_abc393_f.cpp) |
| [Dynamic_LIS.cpp](Dynamic_LIS.cpp) | [挿入・削除・置換後のLIS長（ローカル検証）](../Verify/current/submissions/dynamic_lis_edits.cpp) |
| [Capped_Range_LIS.cpp](Capped_Range_LIS.cpp) | [点更新後の上限付き区間LIS（ローカル検証）](../Verify/current/submissions/capped_range_lis.cpp) |
| [Concave_Min_Plus_Convolution.cpp](Concave_Min_Plus_Convolution.cpp) | [Min Plus Convolution (Concave and Arbitrary)](../Verify/current/submissions/min_plus_convolution_concave_arbitrary.cpp) |
| [Common_Interval_Decomposition.cpp](Common_Interval_Decomposition.cpp) | [Common Interval Decomposition Tree](../Verify/current/submissions/common_interval_decomposition_tree.cpp) |
| [Interval_Scheduling.cpp](Interval_Scheduling.cpp) | [Meeting Room Reservation](../Verify/current/submissions/interval_schedule_max_weight.cpp)<br>[Interval Scheduling Problem](../Verify/current/submissions/interval_schedule_max_count.cpp)<br>[UTPC 2012 H - 区間スケジューリングクエリ](../Verify/current/submissions/interval_schedule_queries.cpp) |
| [Interval_Set_Intersections.cpp](Interval_Set_Intersections.cpp) | [ABC365 G - AtCoder Office](../Verify/current/submissions/interval_set_intersections.cpp) |
| [Isotonic_Regression.cpp](Isotonic_Regression.cpp) | [ABC341 G - Highest Ratio](../Verify/current/submissions/isotonic_regression.cpp)<br>[AWC0100 N - 株価の補正](../Verify/current/submissions/isotonic_regression_l1.cpp) |
| [Grouped_Isotonic_Regression.cpp](Grouped_Isotonic_Regression.cpp) | [ABC490 G - Line of 8 Colors](../Verify/current/submissions/grouped_isotonic_regression.cpp) |
| [Parallel_Binary_Search.cpp](Parallel_Binary_Search.cpp) | [Stamp Rally](../Verify/current/submissions/parallel_binary_search_stamp_rally.cpp) |
| [Range_Mex.cpp](Range_Mex.cpp) | [Mex Min](../Verify/current/submissions/range_mex_min.cpp)<br>[Mex Ranges](../Verify/current/submissions/subarray_mex_histogram.cpp) |
| [Rollback_LIS.cpp](Rollback_LIS.cpp) | [LIS on Tree](../Verify/current/submissions/rollback_lis_tree.cpp) |
| [Subset_Sum_Meet_In_Middle.cpp](Subset_Sum_Meet_In_Middle.cpp) | [Programming Contest](../Verify/current/submissions/subset_sum_meet_in_middle_max.cpp) |
| [Pair_Xor_Order.cpp](Pair_Xor_Order.cpp) | [yukicoder No.2977 - Kth Xor Pair](../Verify/current/submissions/pair_xor_order.cpp) |
| [Interval_LIS.cpp](Interval_LIS.cpp) | [Uncertain LIS](../Verify/current/submissions/interval_lis.cpp) |
| [LIS_Statistics.cpp](LIS_Statistics.cpp) | [最長増加部分列の数え上げ](../Verify/current/submissions/lis_count.cpp)<br>[Intersection of LIS](../Verify/current/submissions/lis_intersection.cpp) |
| [Permutation_Order.cpp](Permutation_Order.cpp) | [yukicoder No.1311 - Reverse Permutation Index](../Verify/current/submissions/permutation_order_inverse.cpp) |
| [State_Cycle.cpp](State_Cycle.cpp) | [Sequence Sum](../Verify/current/submissions/state_cycle_sequence_sum.cpp) |
| [Adjacent_Swap_Distance.cpp](Adjacent_Swap_Distance.cpp) | [Swaps 2](../Verify/current/submissions/adjacent_swap_distance.cpp) |
| [Pair_Product_Order.cpp](Pair_Product_Order.cpp) | [Pairs](../Verify/current/submissions/pair_product_order.cpp)<br>[億マス計算](../Verify/current/submissions/pair_product_order_cartesian.cpp) |
| [Modular_Pair_Sum_Order.cpp](Modular_Pair_Sum_Order.cpp) | [Matrix Sort](../Verify/current/submissions/modular_pair_sum_order.cpp) |
| [Optimal_Adjacent_Merge.cpp](Optimal_Adjacent_Merge.cpp) | [N - Slimes](../Verify/current/submissions/optimal_adjacent_merge_dp_n.cpp) |
| [Weighted_Monotone_Matching.cpp](Weighted_Monotone_Matching.cpp) | [Flowers](../Verify/current/submissions/weighted_monotone_matching_flowers.cpp)<br>[Dividing Subsequence](../Verify/current/submissions/weighted_monotone_matching_dividing.cpp) |
| [Knapsack_By_Value.cpp](Knapsack_By_Value.cpp) | [E - Knapsack 2](../Verify/current/submissions/knapsack_by_value_dp_e.cpp) |
| [Top_K_Cartesian_Sums.cpp](Top_K_Cartesian_Sums.cpp) | [D - Cake 123](../Verify/current/submissions/top_k_cartesian_sums_abc123_d.cpp) |
| [Largest_Rectangle.cpp](Largest_Rectangle.cpp) | [C - Mandarin Orange](../Verify/current/submissions/largest_histogram_rectangle_abc189_c.cpp)<br>[Largest Rectangle](../Verify/current/submissions/largest_grid_rectangle_dpl_3_b.cpp) |
| [Subarray_Extrema.cpp](Subarray_Extrema.cpp) | [B - Minimum Sum](../Verify/current/submissions/subarray_extrema_agc005_b.cpp) |
| [Sparse_Knapsack.cpp](Sparse_Knapsack.cpp) | [No.626 Randomized 01 Knapsack](../Verify/current/submissions/sparse_knapsack_yuki626.cpp) |
| [Digit_DP.cpp](Digit_DP.cpp) | [S - Digit Sum](../Verify/current/submissions/digit_dp_dp_s.cpp) |
| [Maximum_Subarray.cpp](Maximum_Subarray.cpp) | [Max Rectangular Subarray Sum](../Verify/current/submissions/maximum_submatrix_awc0097_d.cpp) |
| [Exact_Cover.cpp](Exact_Cover.cpp) | [Tiling](../Verify/current/submissions/exact_cover_abc345_d.cpp) |
| [Nonadjacent_Selection.cpp](Nonadjacent_Selection.cpp) | [Red and Blue Lamps](../Verify/current/submissions/nonadjacent_selection_abc218_h.cpp) |
| [Monge_Shortest_Paths.cpp](Monge_Shortest_Paths.cpp) | [Baseball](../Verify/current/submissions/monge_shortest_paths_baseball.cpp) |
| [Coordinate_Compression.cpp](Coordinate_Compression.cpp) | [ABC213 C - Reorder Cards](../Verify/current/submissions/coordinate_compression.cpp) |
| [Subtraction_Game.cpp](Subtraction_Game.cpp) | [Stones](../Verify/current/submissions/subtraction_game_dp_k.cpp)<br>[Game 3](../Verify/current/submissions/subtraction_game_tessoku_a34.cpp) |
| [Alien_Trick.cpp](Alien_Trick.cpp) | [More ABC](../Verify/current/submissions/alien_trick_abc462_f.cpp) |
| [Pair_Sum_Order.cpp](Pair_Sum_Order.cpp) | [2つの数の和](../Verify/current/submissions/pair_sum_order_count.cpp)<br>[Handshake](../Verify/current/submissions/pair_sum_order_handshake.cpp) |
| [Adjacent_Swap_Parity.cpp](Adjacent_Swap_Parity.cpp) | [Swap K times](../Verify/current/submissions/adjacent_swap_parity_arc214_e.cpp) |
| [Subarray_Median_Order.cpp](Subarray_Median_Order.cpp) | [Median of Medians](../Verify/current/submissions/subarray_median_order.cpp) |
| [Lexicographic_Subsequence.cpp](Lexicographic_Subsequence.cpp) | [Smallest Subsequence（★5）](../Verify/current/submissions/lexicographic_subsequence.cpp) |
| [Disjoint_Subarray_Max_Sum.cpp](Disjoint_Subarray_Max_Sum.cpp) | [交わらない部分配列の最大和](../Verify/current/submissions/disjoint_subarray_max_sum.cpp) |
| [Cyclic_Inversion_Statistics.cpp](Cyclic_Inversion_Statistics.cpp) | [Shift and Inversions](../Verify/current/submissions/cyclic_rotation_inversions.cpp)<br>[Reverse and Reverse](../Verify/current/submissions/cyclic_rotation_inversions_adjacent_swaps.cpp) |
| [Bounded_Zigzag_Subsequence.cpp](Bounded_Zigzag_Subsequence.cpp) | [Exhibition Order Jumping Up and Down](../Verify/current/submissions/bounded_zigzag_subsequence.cpp) |
| [Subarray_Aggregate_Runs.cpp](Subarray_Aggregate_Runs.cpp) | [Make One With GCD 2](../Verify/current/submissions/subarray_aggregate_runs_yuki1036.cpp) |
| [Multiset_Permutation.cpp](Multiset_Permutation.cpp) | [aab aba baa](../Verify/current/submissions/multiset_permutation_abc202_d.cpp)<br>[One More aab aba baa](../Verify/current/submissions/multiset_permutation_abc215_c.cpp) |
| [Eytzinger_Search.cpp](Eytzinger_Search.cpp) | [C - Counting 2](../Verify/current/submissions/eytzinger_search.cpp) |
| [Maximum_Allowed_Pair.cpp](Maximum_Allowed_Pair.cpp) | [Set Meal](../Verify/current/submissions/maximum_allowed_pair.cpp) |
| [Narrow_Grid_Domino_Packings.cpp](Narrow_Grid_Domino_Packings.cpp) | [No.621 3 x N グリッド上のドミノの置き方の数](../Verify/current/submissions/narrow_grid_domino_packings.cpp) |
| [Binary_Grid_Squares.cpp](Binary_Grid_Squares.cpp) | [Defect-free Squares](../Verify/current/submissions/binary_grid_squares.cpp) |
| [Knuth_Interval_DP.cpp](Knuth_Interval_DP.cpp) | [Joining of Circular Tablets](../Verify/current/submissions/knuth_interval_dp.cpp) |
| [Target_Sum_Subrectangles.cpp](Target_Sum_Subrectangles.cpp) | [Balanced Rectangles](../Verify/current/submissions/target_sum_subrectangles.cpp) |
| [Sparse_Obstacle_Grid_Paths.cpp](Sparse_Obstacle_Grid_Paths.cpp) | [Grid 2](../Verify/current/submissions/sparse_obstacle_grid_paths.cpp) |
| [Dominance_Counts.cpp](Dominance_Counts.cpp) | [Jealous Two](../Verify/current/submissions/dominance_counts.cpp) |
| [Clamped_Translation.cpp](Clamped_Translation.cpp) | [Filters](../Verify/current/submissions/clamped_translation.cpp) |
| [Forbidden_Sum_Partitions.cpp](Forbidden_Sum_Partitions.cpp) | [Avoid K Partition](../Verify/current/submissions/forbidden_sum_partitions.cpp) |
| [Interval_Cover_Subsets.cpp](Interval_Cover_Subsets.cpp) | [F - Strongly Connected 2](../Verify/current/submissions/interval_cover_subsets.cpp) |
| [Line_Chip_Firing.cpp](Line_Chip_Firing.cpp) | [Split Pairs](../Verify/current/submissions/line_chip_firing_yuki3801.cpp) |
| [Subarray_Frequency_Windows.cpp](Subarray_Frequency_Windows.cpp) | [There are few types of elements](../Verify/current/submissions/subarray_frequency_windows_distinct.cpp)<br>[細長いお菓子](../Verify/current/submissions/subarray_frequency_windows_unique.cpp) |
| [Subarray_Sum_Counts.cpp](Subarray_Sum_Counts.cpp) | [Intensive Summer Vacation Training](../Verify/current/submissions/subarray_sum_counts_length.cpp)<br>[Count Interval](../Verify/current/submissions/subarray_sum_counts_equal.cpp) |
| [Weighted_Interval_Stabbing.cpp](Weighted_Interval_Stabbing.cpp) | [Intervals](../Verify/current/submissions/weighted_interval_stabbing.cpp) |
| [Deadline_Job_Selection.cpp](Deadline_Job_Selection.cpp) | [Gravy Jobs](../Verify/current/submissions/deadline_job_selection.cpp) |
| [Inversion_Limited_Partitions.cpp](Inversion_Limited_Partitions.cpp) | [Partitions and Inversions](../Verify/current/submissions/inversion_limited_partitions.cpp) |
| [Dyadic_Interval_Cover.cpp](Dyadic_Interval_Cover.cpp) | [Divide Interval](../Verify/current/submissions/dyadic_interval_cover_abc349_d.cpp) |
| [Josephus.cpp](Josephus.cpp) | [Joseph's Potato](../Verify/current/submissions/josephus_survivor_aoj0085.cpp) |
| [Longest_Bitonic_Subsequence.cpp](Longest_Bitonic_Subsequence.cpp) | [Chimera](../Verify/current/submissions/longest_bitonic_subsequence.cpp) |
| [Exact_Subarray_Extrema.cpp](Exact_Subarray_Extrema.cpp) | [Max Min](../Verify/current/submissions/exact_subarray_extrema.cpp) |

問題URL、追加APIの補足検査、現在版の判定状況は[Verify一覧](../Verify/current/README.md)を参照してください。

入力の前提と使用例は、[行列変換](../Document/matrix_transform.md)・[組合せマスク](../Document/combination_masks.md)・[Radix Sort](../Document/radix_sort.md)の各ページを参照してください。
