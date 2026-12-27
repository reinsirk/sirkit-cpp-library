# 数論・組合せ・変換

各ライブラリは必要な標準ヘッダーを含み、単独で貼り付けられます。

余りを使って四則演算を続けるには [ModInt.cpp](ModInt.cpp) を使います。法をコンパイル時に指定する型と、入力から設定する型があります。[使い方](../Document/modint.md)・[使用例](../Examples/modint_example.cpp)

[Floor_Sum.cpp](Floor_Sum.cpp) だけで、一次式を定数で割って切り下げた商の和、添字で重み付けした和、二乗和、余りの最小値を求められます。[床関数の和の使い方](../Document/floor_sum.md)・[使用例](../Examples/floor_sum_example.cpp)

整数の商 `n / i` が一定になる `i` の区間を列挙するなら [Floor_Quotients.cpp](Floor_Quotients.cpp)、床関数が作る階段に沿って積を取るなら [Floor_Path_Product.cpp](Floor_Path_Product.cpp) を使います。

| ファイル | 対応する検証 |
| --- | --- |
| [Combination/Binomial_Mod.cpp](Combination/Binomial_Mod.cpp) | [Binomial Coefficient](../Verify/current/submissions/binomial_integer_split.cpp) |
| [Combination/ModInt_Binomial.cpp](Combination/ModInt_Binomial.cpp) | [Binomial Coefficient](../Verify/current/submissions/binomial_modint_split.cpp) |
| [Combination/Prime_Binomial.cpp](Combination/Prime_Binomial.cpp) | [Binomial Coefficient (Prime Mod)](../Verify/current/submissions/binomial_prime_split.cpp) |
| [Combination_AtCoderMod.cpp](Combination_AtCoderMod.cpp) | [Binomial Coefficient (Prime Mod)](../Verify/current/submissions/binomial_prime.cpp) |
| [Combination_Mod.cpp](Combination_Mod.cpp) | [Binomial Coefficient](../Verify/current/submissions/binomial_integer.cpp) |
| [Eratosthenes.cpp](Eratosthenes.cpp) | [Enumerate Primes](../Verify/current/submissions/eratosthenes.cpp) |
| [Fraction.cpp](Fraction.cpp) | [分数の比較](../Verify/current/submissions/fraction_sort.cpp)・[四則演算](../Verify/current/submissions/fraction_arithmetic.cpp) |
| [Zeta/Bitwise_Convolution.cpp](Zeta/Bitwise_Convolution.cpp) | [Bitwise And Convolution](../Verify/current/submissions/zeta_and_split.cpp) |
| [Zeta/Divisor_Multiple_Transform.cpp](Zeta/Divisor_Multiple_Transform.cpp) | [GCD Convolution](../Verify/current/submissions/zeta_gcd_transform_split.cpp) |
| [Zeta/Gcd_Lcm_Convolution.cpp](Zeta/Gcd_Lcm_Convolution.cpp) | [GCD Convolution](../Verify/current/submissions/zeta_gcd_conv_split.cpp) |
| [Zeta/Set_Transform.cpp](Zeta/Set_Transform.cpp) | [Bitwise And Convolution](../Verify/current/submissions/zeta_set_as_and_split.cpp) |
| [Zeta/Sieve.cpp](Zeta/Sieve.cpp) | [Prime Factorization](../Verify/current/submissions/zeta_sieve_factorize_split.cpp) |
| [Zeta/Sparse_Transform.cpp](Zeta/Sparse_Transform.cpp) | [GCD Convolution](../Verify/current/submissions/zeta_sparse_gcd_split.cpp) |
| [Zeta_Mebius.cpp](Zeta_Mebius.cpp) | [Bitwise And Convolution](../Verify/current/submissions/zeta_and_full.cpp) |
| [prime_judge(Miller-Rabin).cpp](prime_judge(Miller-Rabin).cpp) | [Primality Test](../Verify/current/submissions/primality.cpp) |
| [Pollard_Rho.cpp](Pollard_Rho.cpp) | [Factorize](../Verify/current/submissions/pollard_rho_factorize.cpp) |
| [Formal_Power_Series.cpp](Formal_Power_Series.cpp) | [inverse of Formal Power Series](../Verify/current/submissions/fps_inverse.cpp)・[log of Formal Power Series](../Verify/current/submissions/fps_log.cpp)・[exp of Formal Power Series](../Verify/current/submissions/fps_exp.cpp)・[pow of Formal Power Series](../Verify/current/submissions/fps_pow.cpp)・[sqrt of Formal Power Series](../Verify/current/submissions/fps_sqrt.cpp)・[Division of Polynomials](../Verify/current/submissions/fps_divmod.cpp) |
| [Xor_Basis.cpp](Xor_Basis.cpp) | [Xor Sum 3](../Verify/current/submissions/xor_basis.cpp) |
| [Berlekamp_Massey.cpp](Berlekamp_Massey.cpp) | [Find Linear Recurrence](../Verify/current/submissions/berlekamp_massey.cpp) |
| [Linear_Recurrence.cpp](Linear_Recurrence.cpp) | [Kth term of Linearly Recurrent Sequence](../Verify/current/submissions/linear_recurrence.cpp) |
| [Matrix.cpp](Matrix.cpp) | [Matrix Product](../Verify/current/submissions/matrix_product.cpp)・[Pow of Matrix](../Verify/current/submissions/matrix_power.cpp) |
| [Gaussian_Elimination.cpp](Gaussian_Elimination.cpp) | [Determinant](../Verify/current/submissions/matrix_determinant.cpp)・[Inverse Matrix](../Verify/current/submissions/matrix_inverse.cpp)・[Rank of Matrix](../Verify/current/submissions/matrix_rank.cpp)・[System of Linear Equations](../Verify/current/submissions/matrix_linear_system.cpp) |
| [Binary_Matrix.cpp](Binary_Matrix.cpp) | [Matrix Product (Mod 2)](../Verify/current/submissions/binary_matrix_product.cpp)・[Rank of Matrix (Mod 2)](../Verify/current/submissions/binary_matrix_rank.cpp)・[Determinant of Matrix (Mod 2)](../Verify/current/submissions/binary_matrix_det.cpp)・[Inverse Matrix (Mod 2)](../Verify/current/submissions/binary_matrix_inverse.cpp)・[System of Linear Equations (Mod 2)](../Verify/current/submissions/binary_matrix_solve.cpp) |
| [Convolution.cpp](Convolution.cpp) | [Convolution (Mod 1,000,000,007)](../Verify/current/submissions/convolution_any_mod.cpp)・[G - Fine Triplets](../Verify/current/submissions/convolution_integer_triplets.cpp) |
| [Polynomial.cpp](Polynomial.cpp) | [Multipoint Evaluation](../Verify/current/submissions/multipoint_evaluation.cpp)・[Polynomial Interpolation](../Verify/current/submissions/polynomial_interpolation.cpp)・[Polynomial Taylor Shift](../Verify/current/submissions/polynomial_taylor_shift.cpp) |
| [ModInt.cpp](ModInt.cpp) | [ABC104 D - We Love ABC](../Verify/current/submissions/modint_abc104_d.cpp) |
| [Modular_Arithmetic.cpp](Modular_Arithmetic.cpp) | [Sqrt Mod](../Verify/current/submissions/modular_sqrt.cpp)・[050 - Power](../Verify/current/submissions/modular_power.cpp)・[E - Throne](../Verify/current/submissions/linear_congruence.cpp)・[E - Oversleeping](../Verify/current/submissions/chinese_remainder.cpp) |
| [Extended_Gcd.cpp](Extended_Gcd.cpp) | [S = 1](../Verify/current/submissions/extended_gcd_abc340_f.cpp) |
| [Floor_Sum.cpp](Floor_Sum.cpp) | [Sum of Floor of Linear](../Verify/current/submissions/floor_sum.cpp)・[Min of Mod of Linear](../Verify/current/submissions/min_of_mod_of_linear.cpp) |
| [Floor_Sum_Sqrt.cpp](Floor_Sum_Sqrt.cpp) | [ABC488 G - Simple Math ?](../Verify/current/submissions/floor_sum_sqrt.cpp) |
| [Bounded_Linear_Equation.cpp](Bounded_Linear_Equation.cpp) | [ABC315 G - Ai + Bj + Ck = X](../Verify/current/submissions/bounded_linear_equation.cpp) |
| [Floor_Quotients.cpp](Floor_Quotients.cpp) | [Enumerate Quotients](../Verify/current/submissions/enumerate_quotients.cpp) |
| [Integer_Root.cpp](Integer_Root.cpp) | [Kth Root Integer](../Verify/current/submissions/kth_root_integer.cpp) |
| [Stern_Brocot_Tree.cpp](Stern_Brocot_Tree.cpp) | [Stern–Brocot Tree](../Verify/current/submissions/stern_brocot_tree.cpp)・[Rational Approximation](../Verify/current/submissions/rational_approximation.cpp) |
| [Discrete_Logarithm.cpp](Discrete_Logarithm.cpp) | [Discrete Logarithm Mod](../Verify/current/submissions/discrete_logarithm_mod.cpp) |
| [Prime_Counting.cpp](Prime_Counting.cpp) | [Counting Primes](../Verify/current/submissions/counting_primes.cpp) |
| [Determinant_Arbitrary_Mod.cpp](Determinant_Arbitrary_Mod.cpp) | [Determinant of Matrix (Arbitrary Mod)](../Verify/current/submissions/matrix_det_arbitrary_mod.cpp) |
| [Tetration_Mod.cpp](Tetration_Mod.cpp) | [Tetration Mod](../Verify/current/submissions/tetration_mod.cpp) |
| [Characteristic_Polynomial.cpp](Characteristic_Polynomial.cpp) | [Characteristic Polynomial](../Verify/current/submissions/characteristic_polynomial.cpp) |
| [Set_Power_Series.cpp](Set_Power_Series.cpp) | [Subset Convolution](../Verify/current/submissions/subset_convolution.cpp)・[Exp of Set Power Series](../Verify/current/submissions/exp_of_set_power_series.cpp)・[Log of Set Power Series](../Verify/current/submissions/log_of_set_power_series.cpp) |
| [Min_Sum_Subset_Convolution.cpp](Min_Sum_Subset_Convolution.cpp) | [U - Grouping](../Verify/current/submissions/min_sum_subset_convolution_dp_u.cpp) |
| [Range_Xor_Basis.cpp](Range_Xor_Basis.cpp) | [H - Xor Query](../Verify/current/submissions/range_xor_basis.cpp) |
| [Combinatorial_Sequences.cpp](Combinatorial_Sequences.cpp) | [Partition Function](../Verify/current/submissions/partition_function.cpp)・[Bell Number](../Verify/current/submissions/bell_number.cpp)・[Stirling Number of the First Kind](../Verify/current/submissions/stirling_number_of_the_first_kind.cpp)・[Stirling Number of the Second Kind](../Verify/current/submissions/stirling_number_of_the_second_kind.cpp)・[Montmort Number](../Verify/current/submissions/montmort_number_mod.cpp)・[Counting Subset Sum](../Verify/current/submissions/sharp_p_subset_sum.cpp)・[Bernoulli Number](../Verify/current/submissions/bernoulli_number.cpp) |
| [Polynomial_Prefix_Sum.cpp](Polynomial_Prefix_Sum.cpp) | [Prefix Sum of Polynomial](../Verify/current/submissions/prefix_sum_of_polynomial.cpp) |
| [Modular_Kth_Root.cpp](Modular_Kth_Root.cpp) | [Kth Root (Mod)](../Verify/current/submissions/kth_root_mod.cpp) |
| [Multivariate_Convolution.cpp](Multivariate_Convolution.cpp) | [Multidimensional Convolution (Truncated)](../Verify/current/submissions/multivariate_convolution.cpp) |
| [Multiplicative_Convolution.cpp](Multiplicative_Convolution.cpp) | [Multiplicative Convolution (Prime Mod)](../Verify/current/submissions/mul_modp_convolution.cpp)・[Multiplicative Convolution (Mod 2^N)](../Verify/current/submissions/mul_mod2n_convolution.cpp) |
| [Adjugate_Matrix.cpp](Adjugate_Matrix.cpp) | [Adjugate Matrix](../Verify/current/submissions/adjugate_matrix.cpp) |
| [Consecutive_Polynomial_Evaluation.cpp](Consecutive_Polynomial_Evaluation.cpp) | [Shift of Sampling Points of Polynomial](../Verify/current/submissions/shift_of_sampling_points_of_polynomial.cpp) |
| [Primitive_Root.cpp](Primitive_Root.cpp) | [Primitive Root](../Verify/current/submissions/primitive_root.cpp) |
| [Sparse_Matrix_Determinant.cpp](Sparse_Matrix_Determinant.cpp) | [Determinant of Sparse Matrix](../Verify/current/submissions/sparse_matrix_det.cpp) |
| [Pfaffian.cpp](Pfaffian.cpp) | [Pfaffian of Matrix](../Verify/current/submissions/pfaffian_of_matrix.cpp) |
| [Two_Square_Sum.cpp](Two_Square_Sum.cpp) | [Represent A Number As Two Square Sum](../Verify/current/submissions/two_square_sum.cpp) |
| [Nim_Product.cpp](Nim_Product.cpp) | [Nim Product (64 bit)](../Verify/current/submissions/nim_product_64.cpp) |
| [Counting_Squarefrees.cpp](Counting_Squarefrees.cpp) | [Counting Square-free Integers](../Verify/current/submissions/counting_squarefrees.cpp) |
| [Summatory_Totient.cpp](Summatory_Totient.cpp) | [Sum of Totient Function](../Verify/current/submissions/sum_of_totient_function.cpp) |
| [Gaussian_Integer_GCD.cpp](Gaussian_Integer_GCD.cpp) | [GCD of Gaussian Integers](../Verify/current/submissions/gcd_of_gaussian_integers.cpp) |
| [Polynomial_Sequence_Product.cpp](Polynomial_Sequence_Product.cpp) | [Product of Polynomial Sequence](../Verify/current/submissions/product_of_polynomial_sequence.cpp) |
| [Exponential_Polynomial_Sum.cpp](Exponential_Polynomial_Sum.cpp) | [Sum of Exponential Times Polynomial](../Verify/current/submissions/sum_of_exponential_times_polynomial.cpp)・[Sum of Exponential Times Polynomial (Limit)](../Verify/current/submissions/sum_of_exponential_times_polynomial_limit.cpp) |
| [Sparse_Formal_Power_Series.cpp](Sparse_Formal_Power_Series.cpp) | [Inverse of Formal Power Series (Sparse)](../Verify/current/submissions/inv_of_formal_power_series_sparse.cpp) |
| [Geometric_Polynomial.cpp](Geometric_Polynomial.cpp) | [Multipoint Evaluation on Geometric Sequence](../Verify/current/submissions/multipoint_evaluation_on_geometric_sequence.cpp)・[Polynomial Interpolation on Geometric Sequence](../Verify/current/submissions/polynomial_interpolation_on_geometric_sequence.cpp) |
| [Consecutive_Linear_Recurrence.cpp](Consecutive_Linear_Recurrence.cpp) | [Consecutive Terms of Linear Recurrent Sequence](../Verify/current/submissions/consecutive_terms_of_linear_recurrent_sequence.cpp) |
| [Newton_Basis.cpp](Newton_Basis.cpp) | [Conversion from Monomial Basis to Newton Basis](../Verify/current/submissions/conversion_from_monomial_basis_to_newton_basis.cpp) |
| [Xor_Basis_Intersection.cpp](Xor_Basis_Intersection.cpp) | [Intersection of F_2 Vector Spaces](../Verify/current/submissions/intersection_of_f2_vector_spaces.cpp) |
| [Walsh_Hadamard.cpp](Walsh_Hadamard.cpp) | [Bitwise XOR Convolution](../Verify/current/submissions/bitwise_xor_convolution.cpp) |

用途に合うファイルの選び方は[二項係数](Combination/README.md)・[ゼータ／メビウス変換](Zeta/README.md)を参照してください。Mintは利用側で用意します。

問題URL、追加APIの補足検査、現在版の判定状況は[Verify一覧](../Verify/current/README.md)を参照してください。

64ビット素数判定・指定底の検査・前後の素数探索は[説明](../Document/primality.md)と[使用例](../Examples/primality_example.cpp)を参照してください。

64ビット整数による分数の四則演算・厳密比較・丸めは[説明](../Document/fraction.md)と[使用例](../Examples/fraction_example.cpp)を参照してください。

## 多項式

| ファイル | 対応する検証 |
| --- | --- |
| [NTT.cpp](NTT.cpp) | [Convolution (Mod 998244353)](../Verify/current/submissions/ntt_convolution.cpp) |
| [Big_Integer.cpp](Big_Integer.cpp) | [Division of Big Integers](../Verify/current/submissions/division_of_big_integers.cpp)<br>[Division of Hex Big Integers](../Verify/current/submissions/division_of_hex_big_integers.cpp)<br>[Addition of Big Integers](../Verify/current/submissions/addition_of_big_integers.cpp)<br>[Multiplication of Big Integers](../Verify/current/submissions/multiplication_of_big_integers.cpp)<br>[Addition of Hex Big Integers](../Verify/current/submissions/addition_of_hex_big_integers.cpp)<br>[Multiplication of Hex Big Integers](../Verify/current/submissions/multiplication_of_hex_big_integers.cpp) |
| [Bivariate_Formal_Power_Series.cpp](Bivariate_Formal_Power_Series.cpp) | [Inv of Bivariate Formal Power Series](../Verify/current/submissions/inv_of_formal_power_series_2d.cpp) |
| [Bounded_Nondecreasing_Sequences.cpp](Bounded_Nondecreasing_Sequences.cpp) | [Number of Increasing Sequences Between Two Sequences](../Verify/current/submissions/number_of_increasing_sequences_between_two_sequences.cpp) |
| [Combination/Binomial_Prefix_Sum.cpp](Combination/Binomial_Prefix_Sum.cpp) | [Prefix Sum of Binomial Coefficient](../Verify/current/submissions/prefix_sum_of_binomial_coefficient.cpp) |
| [Combination/Q_Binomial.cpp](Combination/Q_Binomial.cpp) | [q-Binomial Coefficient (Prime Mod)](../Verify/current/submissions/q_binomial_coefficient_prime_mod.cpp) |
| [Dirichlet_Prefix_Sums.cpp](Dirichlet_Prefix_Sums.cpp) | [Dirichlet Convolution and Prefix Sums](../Verify/current/submissions/dirichlet_convolution_and_prefix_sums.cpp)<br>[Dirichlet Inverse and Prefix Sums](../Verify/current/submissions/dirichlet_inverse_and_prefix_sums.cpp) |
| [Fast_Factorial.cpp](Fast_Factorial.cpp) | [Factorial](../Verify/current/submissions/factorial.cpp)<br>[Many Factorials](../Verify/current/submissions/many_factorials.cpp) |
| [Hafnian.cpp](Hafnian.cpp) | [Hafnian of Matrix](../Verify/current/submissions/hafnian_of_matrix.cpp) |
| [Multiplicative_Prefix_Sums.cpp](Multiplicative_Prefix_Sums.cpp) | [Sum of Multiplicative Function](../Verify/current/submissions/sum_of_multiplicative_function.cpp) |
| [Polynomial_GCD.cpp](Polynomial_GCD.cpp) | [Inv of Polynomials](../Verify/current/submissions/inv_of_polynomials.cpp) |
| [Polynomial_Roots.cpp](Polynomial_Roots.cpp) | [Polynomial Root Finding (Mod 998244353)](../Verify/current/submissions/polynomial_root_finding.cpp) |
| [Prime_Discrete_Logarithm.cpp](Prime_Discrete_Logarithm.cpp) | [Discrete Logarithm (Fixed Mod)](../Verify/current/submissions/discrete_logarithm_fixed_mod.cpp) |
| [Small_Prime_Stirling.cpp](Small_Prime_Stirling.cpp) | [Stirling Number of the First Kind (Small p, Large n)](../Verify/current/submissions/stirling_number_of_the_first_kind_small_p_large_n.cpp)<br>[Stirling Number of the Second Kind (Small p, Large n)](../Verify/current/submissions/stirling_number_of_the_second_kind_small_p_large_n.cpp) |
| [Stirling_Columns.cpp](Stirling_Columns.cpp) | [Stirling Number of the First Kind (Fixed K)](../Verify/current/submissions/stirling_number_of_the_first_kind_fixed_k.cpp)<br>[Stirling Number of the Second Kind (Fixed K)](../Verify/current/submissions/stirling_number_of_the_second_kind_fixed_k.cpp) |
| [FPS_Composition.cpp](FPS_Composition.cpp) | [Composition of Formal Power Series](../Verify/current/submissions/composition_of_formal_power_series.cpp)<br>[Composition of Formal Power Series (Large)](../Verify/current/submissions/composition_of_formal_power_series_large.cpp)<br>[Compositional Inverse of Formal Power Series](../Verify/current/submissions/compositional_inverse_of_formal_power_series.cpp)<br>[Compositional Inverse of Formal Power Series (Large)](../Verify/current/submissions/compositional_inverse_of_formal_power_series_large.cpp) |
| [Polynomial_Factorization.cpp](Polynomial_Factorization.cpp) | [Factorization of Polynomial (Mod)](../Verify/current/submissions/factorization_of_polynomials.cpp) |
| [Set_Series_Composition.cpp](Set_Series_Composition.cpp) | [Polynomial Composite Set Power Series](../Verify/current/submissions/polynomial_composite_set_power_series.cpp)<br>[Power Projection of Set Power Series](../Verify/current/submissions/power_projection_of_set_power_series.cpp) |
| [Floor_Path_Product.cpp](Floor_Path_Product.cpp) | [ABC429 G - Sum of Pow of Mod of Linear](../Verify/current/submissions/floor_path_product_abc429_g.cpp) |
| [Floor_Sum_Moments.cpp](Floor_Sum_Moments.cpp) | [ABC402 G - Sum of Prod of Mod of Linear](../Verify/current/submissions/floor_sum_moments_abc402_g.cpp) |
| [Relaxed_Convolution.cpp](Relaxed_Convolution.cpp) | [ABC315 Ex - Typical Convolution Problem](../Verify/current/submissions/relaxed_convolution_abc315_ex.cpp) |
| [Convolution_Recurrence.cpp](Convolution_Recurrence.cpp) | [ABC213 H - Stroll](../Verify/current/submissions/convolution_recurrence.cpp) |
| [Mixed_Radix.cpp](Mixed_Radix.cpp) | [No.696 square1001 and Permutation 5](../Verify/current/submissions/permutation_rank_decimal_yuki696.cpp) |
| [Convolution_Wrap64.cpp](Convolution_Wrap64.cpp) | [Convolution (Mod 2^64)](../Verify/current/submissions/convolution_mod_2_64.cpp) |
| [Cyclic_Multivariate_Convolution.cpp](Cyclic_Multivariate_Convolution.cpp) | [Multidimensional Convolution (Circular)](../Verify/current/submissions/multivariate_convolution_cyclic.cpp) |
| [Permutation_Group.cpp](Permutation_Group.cpp) | [Permutation Group Order](../Verify/current/submissions/permutation_group_order.cpp) |
| [Convolution_F2_64.cpp](Convolution_F2_64.cpp) | [Convolution (F_{2^64})](../Verify/current/submissions/convolution_f2_64.cpp) |
| [Bounded_Compositions.cpp](Bounded_Compositions.cpp) | [M - Candies](../Verify/current/submissions/bounded_composition_counts_dp_m.cpp) |
| [Matrix_Permanent.cpp](Matrix_Permanent.cpp) | [Matching](../Verify/current/submissions/matrix_permanent_dp_o.cpp) |
| [Linear_Matroid_Parity.cpp](Linear_Matroid_Parity.cpp) | [Degree Harmony 2](../Verify/current/submissions/linear_matroid_parity_abc482_g.cpp) |
| [Xor_Two_Independent_Sets.cpp](Xor_Two_Independent_Sets.cpp) | [XOR Bag](../Verify/current/submissions/xor_two_independent_sets_game_x.cpp) |
| [Permutation_Comparison_Count.cpp](Permutation_Comparison_Count.cpp) | [Permutation](../Verify/current/submissions/permutation_comparison_count_dp_t.cpp) |
| [Modular_Shift_Minimum.cpp](Modular_Shift_Minimum.cpp) | [Sum of Min of Mod of Linear](../Verify/current/submissions/modular_shift_minimum_arc182_e.cpp) |
| [Modular_Shift_Mex.cpp](Modular_Shift_Mex.cpp) | [Sum of Mex of Mod of Linear](../Verify/current/submissions/modular_shift_mex_abc465_g.cpp) |
| [Modular_Shift_Sums.cpp](Modular_Shift_Sums.cpp) | [Sum of Mod of Linear](../Verify/current/submissions/modular_shift_sums_abc483_f.cpp) |
| [Tridiagonal_Matrix_Power.cpp](Tridiagonal_Matrix_Power.cpp) | [Pair of Permutations](../Verify/current/submissions/tridiagonal_matrix_power_arc228_e.cpp) |
| [Matrix_Pencil_Determinant.cpp](Matrix_Pencil_Determinant.cpp) | [Inconvenient Kingdom](../Verify/current/submissions/matrix_pencil_determinant_yuki1303.cpp) |
| [Polynomial_Matrix_Product.cpp](Polynomial_Matrix_Product.cpp) | [Catastrophic Roulette](../Verify/current/submissions/polynomial_matrix_product_arc174_c.cpp) |
| [Large_Convolution.cpp](Large_Convolution.cpp) | [Convolution (Large)](../Verify/current/submissions/convolution_mod_large.cpp) |
| [Polynomial_Recurrence.cpp](Polynomial_Recurrence.cpp) | [Beautiful Binary Tree](../Verify/current/submissions/polynomial_recurrence_abc222_h.cpp) |
| [Interval_Matrix_Rank.cpp](Interval_Matrix_Rank.cpp) | [Colorful Spanning Tree](../Verify/current/submissions/interval_matrix_rank_abc399_g.cpp) |
| [Young_Tableau_Count.cpp](Young_Tableau_Count.cpp) | [Vanitas Vanitatum](../Verify/current/submissions/domino_tableau_yuki2149.cpp)<br>[Numbering Blocks](../Verify/current/submissions/young_tableau_numbering_blocks.cpp) |
| [Prefix_Dominant_Compositions.cpp](Prefix_Dominant_Compositions.cpp) | [Prefix Advantage](../Verify/current/submissions/prefix_dominant_compositions_yuki3480.cpp) |
| [Polynomial_Moments.cpp](Polynomial_Moments.cpp) | [Flip Cards](../Verify/current/submissions/polynomial_moments_yuki1875.cpp) |
| [Polynomial_Recurrence_Fit.cpp](Polynomial_Recurrence_Fit.cpp) | [Beautiful Binary Tree](../Verify/current/submissions/polynomial_recurrence_fit_abc222_h.cpp) |
| [Exponential_Coefficient_Transform.cpp](Exponential_Coefficient_Transform.cpp) | [Stochastic Dominance](../Verify/current/submissions/exponential_coefficient_transform_agc076_d.cpp) |
| [Xor_Convolution_Without_Division.cpp](Xor_Convolution_Without_Division.cpp) | [bitwise xor convolution (characteristic 2)](../Verify/current/submissions/xor_convolution_without_division_yuki1901.cpp) |
| [Reeds_Sloane.cpp](Reeds_Sloane.cpp) | [Takahashi's Basics in Education and Learning](../Verify/current/submissions/reeds_sloane_abc129_f.cpp) |
| [Krawtchouk_Transform.cpp](Krawtchouk_Transform.cpp) | [Random Transition](../Verify/current/submissions/krawtchouk_transform_arc133_f.cpp) |
| [Polynomial_Differential_Operator.cpp](Polynomial_Differential_Operator.cpp) | [Differential Equation (Enhanced version)](../Verify/current/submissions/polynomial_differential_operator_yuki2583.cpp) |
| [Ferrers_Rook.cpp](Ferrers_Rook.cpp) | [Flipping Coins 2](../Verify/current/submissions/ferrers_rook_abc272_ex.cpp) |
| [Histogram_Rook_Cover.cpp](Histogram_Rook_Cover.cpp) | [Histogram Rooks](../Verify/current/submissions/histogram_rook_cover_agc041_f.cpp) |
| [Labeled_Tree_Matching_Counts.cpp](Labeled_Tree_Matching_Counts.cpp) | [S - Game](../Verify/current/submissions/labeled_tree_matching_counts.cpp) |
| [Todd_Coxeter.cpp](Todd_Coxeter.cpp) | [関係式で定めた有限モノイド](../Verify/current/submissions/todd_coxeter_reference.cpp) |
| [Weighted_Taylor_Shifts.cpp](Weighted_Taylor_Shifts.cpp) | [Multishift](../Verify/current/submissions/weighted_taylor_shifts_yuki3793.cpp) |
| [Pairwise_Coprime_Progression.cpp](Pairwise_Coprime_Progression.cpp) | [Coprime Arithmetic Progression](../Verify/current/submissions/pairwise_coprime_progression_yuki3832.cpp) |
| [Divisibility_Chains.cpp](Divisibility_Chains.cpp) | [Multiple Sequences](../Verify/current/submissions/divisibility_chain_ends_arc116_c.cpp)<br>[Multiple Chain](../Verify/current/submissions/divisibility_chain_product_yuki2798.cpp) |
| [Poisson_Binomial.cpp](Poisson_Binomial.cpp) | [Coins](../Verify/current/submissions/poisson_binomial.cpp) |
