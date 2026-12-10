# 区間・増分・貪欲法の合成

愚直解の出力を使い、区間の要約、窓の更新式、整列規則を選びます。各機能は探索する式や比較規則を限定しています。学習に使った入力と照合用の入力を分け、候補が照合に失敗した場合は成功として返しません。

## デモで入力と結果を確認する

[Auto の使い方](README.md)の手順で `auto_synthesis` をビルドし、リポジトリのルートで実行します。

```sh
Auto/build/auto_synthesis
Auto/build/auto_synthesis --emit-monoid > interval_monoid.hpp
```

1行目の `Maximum subarray sum: 7` は、`{-7, 3, 4, -2}` の最大部分配列和です。デモは空配列、負の値だけの配列、正負の値が混ざる配列で、愚直解と同じ答えを出す合成規則を探します。最後に学習に使っていない配列で答えを照合します。

自分の区間集計を試すときは、デモの `interval_oracle` を自分の愚直解に置き換え、`intervals` と `interval_holdout` を用意します。生成した `interval_monoid.hpp` を使う場合は、`sirkit_synthesized_interval` にある `lift` で各要素を要約し、`op` でつなぎ、`extract` で答えを取り出します。窓の集計はデモの `sum`、並べ方の目的値は `completion_cost` が愚直解に当たります。 [デモのソース](examples/synthesis.cpp)

## 区間モノイド

```text
synthesize_interval_monoid(oracle, training, holdout = {}, options = {})
    -> std::optional<IntervalMonoidSynthesis>
```

`training` と `holdout` はそれぞれ `span<const vector<int64_t>>` です。オラクルは `span<const int64_t>` を受け取り、答えを整数、真偽値、または `optional<int64_t>` で返します。空区間などで答えが定義されない場合は `nullopt` を使います。学習入力が空、または2群に同じ配列がある場合は例外です。各群内の重複は1回だけ照会します。

区間和、最小値、最大値、最大部分配列和（空の部分配列を許す場合と許さない場合）、同値の最長連続区間、括弧列の整合性を候補とします。括弧は開きを `1`、閉じを `-1` で表します。学習入力に合う候補のうち、小さい状態表現を優先して選びます。未使用入力では選んだ候補だけを照合します。一致すれば `empirically_verified`、未使用入力がなければ `unverified` です。

非負の配列だけでは、区間和と最大部分配列和の答えが同じです。最大部分配列和を探すなら、負の値だけの配列や、最大の区間が途中から始まる配列も学習に含めます。空区間での答えも候補によって異なります。

`with_interval_monoid(result.kind, callback)` は選んだ型 `IntervalMonoid<K>` をテンプレート引数にしてコールバックを呼びます。この型の `e()`、`lift(x)`、`op(left,right)`、`extract(node)` はそれぞれ単位元、1要素の要約、要約の合成、答えの抽出です。C++23 では `sirkit::SegmentTree<M::Node, M::op, M::e>` に渡せます。 `emit_interval_monoid_cpp(kind)` はこれらの関数と `Node` を `sirkit_synthesized_interval` 名前空間に出力します。 [Sirkit のセグメント木](../Document/segment_tree.md)

```cpp
with_interval_monoid(result.kind, [&]<class M>() {
    std::vector<typename M::Node> leaves;
    for (const auto value : input) leaves.push_back(M::lift(value));
    sirkit::SegmentTree<typename M::Node, M::op, M::e> tree(leaves);
    const auto answer = M::extract(tree.prod(left, right));
    // answer は区間 [left, right) の結果。空区間の扱いは規則による。
});
```

最大部分配列は左側だけ、右側だけ、境界をまたぐ場合のいずれかです。最後の場合は左の最大接尾辞と右の最大接頭辞をつなげば得られるので、区間の総和と合わせてこの4項目を要約に持てば連結後の要約を求められます。ほかの候補でも各合成式は連結後の要約を返します。そのため、有効な要約の範囲では連結と同じ結合則が成り立ち、空区間の要約が単位元になります。整数の和を使う操作では中間値を含めて `int64_t` に収まることが前提です。

要約の各操作は定数時間です。候補数を `K`、全サンプルの要素数を `A` とすると、探索では高々 `O(KA)` 回の要約操作を行います。オラクルやサンプルの重複判定の費用は別です。 [AutoLifter の論文](https://arxiv.org/abs/2202.12193)

## 窓の増分処理

```text
synthesize_incremental<Field>(training, holdout, oracle, options = {})
    -> std::optional<IncrementalGuess<Field>>
```

素体上の `vector<Field>` の列を学習用と照合用に渡します。オラクルには集約値を返す関数を渡してください。 `model.terms()` と `model.denominator_power()` で推定した式が取得できます。重複した配列は1回だけ照会し、学習用に含まれる配列は照合用の件数に数えません。

探索するのは、項数 `N`、和 `S`、二乗和 `Q` に関する2次以下の多項式を `N^k`（`0 ≤ k ≤ 2`）で割る式です。例えば母分散なら `(NQ-S²)/N²` です。各学習入力で集約値に分母を掛ければ、分子の未知係数に関して線形な式が得られます。使用する特徴や次数の異なる候補を低い複雑さから試し、既存の消去法で解きます。未使用入力に対して選んだ式を照合しても、未知の全入力での一致は保証されません。

入力の長さが常に同じだと、和と平均は一定の係数を掛けるだけで互いに変換できます。項数に依存する式を調べる場合は、長さや値の分布が異なる入力を学習と照合の両方に用意します。

`IncrementalWindow<Field>(result.model)` は `push_back(x)`、`pop_front()`、`slide(x)`、`value()` を提供します。`slide` は先頭を削除して末尾に要素を追加します。各入力の `(1,x,x²)` を加減すれば要約が更新できるので、更新は窓幅によらず定数回の体演算です。評価には最大10項と、分母があれば1回の逆元計算を使います。窓の要素は削除時に実値が必要なので保持します。空窓の値は空入力を学習に含めた場合に使えます。分母を使うモデルで非空の `N` が法の倍数になる場合は `value()` が `std::domain_error` を送出します。

学習入力数を `T`、各入力の要素数の合計を `A`、試す式の形を `C`、式の単項式数を `B` とすると、オラクルの時間を除いて `O(A+CTB²)` 回の体演算と `O(TB)` の消去用領域を使います。 `oracle_threads` を指定すれば学習用、照合用それぞれの独立した照会を並列化できます。 [Opera の論文](https://arxiv.org/abs/2404.04743)

## 貪欲な整列規則

```text
synthesize_greedy_order<F>(exchange_pairs, holdouts, objective, options = {})
    -> std::optional<GreedySynthesisResult<F>>
find_greedy_counterexample<F>(order, items, objective, options = {})
    -> std::optional<GreedyCounterexample<F>>
smith_weighted_completion_order() -> GreedySynthesisResult<2>
```

各要素は `GreedyItem<F>`（`uint64_t` の特徴量を `F` 個持つ配列）です。目的関数には順列全体を渡します。既定では最小化し、`maximize` を指定すると最大化します。単一特徴の大小と、特徴2つの比の大小から、`std::sort` に渡せる規則を探します。各学習ペアを両順序で評価し、有利な順序に反する規則を落とします。

ペアの学習に使わなかった小入力を `holdouts` に渡します。それぞれ異なる順列を全列挙して最適値を求め、同順位を含めて規則が許すすべての並びが最適なものだけを残します。この照合結果も候補の絞り込みに使います。規則が同順位と判断した2要素の順番を `std::sort` は保証しないため、並び次第で目的値が悪化することがあります。その反例として、規則が許す悪い順列とより良い順列を取得するには `find_greedy_counterexample` を使います。

全順列検査は個数が階乗で増えるため、小入力の照合に限ります。各未使用入力の異なる順列を `P` 個、残った規則を `C` 個、入力長を `n` とすると、その入力では `P` 回の目的関数呼び出しと高々 `O(PCn)` 回の比較を行います。規則が決まった後の整列では `O(n log n)` 回の比較で済みます。比の大小は整数演算で比較します。

`smith_weighted_completion_order()` は、すべての仕事が最初から実行可能な一機械・中断なしの仕事順序に対して `proven` を返します。仕事ごとに処理時間 `p` と重み `w` を持ち、重み付き完了時刻の合計を最小化します。隣り合う `a,b` を入れ替えたとき、元の順序と入れ替え後の目的値の差は `p_a w_b - p_b w_a` です。したがって `p/w` に関する逆転を除くたびに目的値が悪化しません。前後の仕事の完了時刻はこの交換で変わらないため、交換を繰り返して得る整列が全体でも最適になります。 [Smith の原論文](https://doi.org/10.1002/nav.3800030106)

## オラクルの並列評価

```text
evaluate_oracle_batch(inputs, oracle, options = {})
    -> std::vector<OracleResult>
```

既定は `threads = 1` です。複数スレッドでは、空いたスレッドから次の入力を取り出します。戻り値の並び順は元の入力順です。例外が複数あれば、入力順で最初の例外を再送出します。同じバッチのほかの呼び出しは、例外が出たあとも進む場合があります。並列化はコールバックが同時呼び出しに対応し、同じ入力から常に同じ値を返す場合にだけ指定してください。

`oracle_threads` は線形 DP の復元、疎補間の学習評価、増分処理のサンプル照合で使えます。線形 DP では、逐次で選ぶ各基底行の中でまだ照会していない語だけを並列評価します。疎補間では学習点の列を小分けにして並列評価し、因数分解と未使用点の検査は従来どおり行います。並列化でオラクルへの照会数や保証は変わりません。

`-DSIRKIT_AUTO_BENCHMARKS=ON` で作る `auto_bench_oracles` は、同じ線形 DP を1・2・4スレッドで復元します。手元の Core i9-14900K の4論理 CPU に固定し GCC 15.2 で9回測った中央値では、全方式で1,023回照会しました。各文字を64倍に展開して愚直に部分列を数える入力では、1スレッドが11.045 ms、4スレッドが3.135 ms でした。展開しない入力では、それぞれ0.618 msと0.958 msでした。
