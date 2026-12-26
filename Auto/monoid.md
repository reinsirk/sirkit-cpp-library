# 区間モノイドの合成

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/monoid.hpp) · [テスト](tests/monoid.cpp)

配列を左右に分け、それぞれの集計結果をつないで全体の答えを得る方法を探します。学習にはその区間に含まれる値を順番に渡します。

[テンプレートの設定](#テンプレートの設定) · [オプション](#オプション) · [候補が見つからないとき](#候補が見つからないとき)

```text
synthesize_interval_monoid(oracle, training, holdout = {}, options = {})
    -> std::optional<IntervalMonoidSynthesis>
```

`training` は候補を選ぶための配列の集まり、`holdout` は選んだ候補を照合するための別の配列の集まりです。どちらも `span<const vector<int64_t>>` で渡し、例えば `{-7, 3, 4, -2}` が1件の入力に当たります。`oracle` は配列1件を `span<const int64_t>` で受け取り、答えを整数、真偽値、または `optional<int64_t>` で返します。空区間などで答えが定義されない場合は `nullopt` を使います。学習入力が1件もない場合や両方に同じ配列がある場合は `std::invalid_argument` が発生します。各群内の重複は1回だけ照会します。

## テンプレートの設定

[初回設定](README.md#cmake-の初回設定)の後、`Auto/work/interval_monoid/interval_monoid_generate.cpp` を編集します。[原本](template/interval_monoid/interval_monoid_generate.cpp)は空でない連続部分列の和の最大値を求める例です。

- `brute` に、配列1件から答えを求める処理を書きます。原本では `{-8, -2, -5}` の答えは `-2`、空の配列の答えは `std::nullopt` です。
- `samples` は学習用の `training` です。区間和と最大部分配列和を区別するなら、`{4, -1, 3, -8}` を入れます。区間和は `-2`、最大部分配列和は `6` です。
- `validation` は照合用の `holdout` です。`samples` とは別の配列で、選んだ規則が正しいかを確かめます。

## オプション

生成プログラムで `synthesize_interval_monoid` を呼ぶ行を次のように置き換えると、入力の件数と要素数を制限できます。第4引数を省略すると、両方とも既定値を使います。

```cpp
synth::IntervalMonoidOptions options;
options.max_samples = 6;
options.max_input_elements = 14;
const auto result = synth::synthesize_interval_monoid(brute, samples, validation, options);
```

### `max_samples`　配列の合計件数（既定値 4,096）

原本は学習用3件と照合用3件で、合計6件です。空の配列も1件に数えます。

### `max_input_elements`　配列に含まれる要素数の合計（既定値 1,000,000）

原本は学習用7要素と照合用7要素で、合計14要素です。空の配列は0要素です。

両方の上限とも重複を除く前の入力に適用します。超えると `std::length_error` が発生します。`sample budget exceeded` なら件数、`element budget exceeded` なら要素数を確認してください。生成後に解答が処理する配列の長さは、この設定では制限されません。

## 候補が見つからないとき

`No matching interval monoid.` と表示されたら、[候補の一覧](#候補の選び方と計算量)に目的の規則があるか確認します。照合で不一致が見つかっても、次の候補は試しません。不一致になる配列を学習用に移し、別の配列を照合用に追加してください。

成功時は `result->training_matches` で学習用の全例に合った候補数、`result->holdout_cases` で照合した配列の件数、`result->oracle_calls` で愚直解を呼んだ合計回数が分かります。候補が複数残るときは、答えに差が出る配列を学習用に追加します。

## 2つの区間の和をまとめる

```cpp
#include <sirkit/synthesis/monoid.hpp>
#include <cstdint>
#include <iostream>
#include <span>
#include <vector>

int main()
{
    namespace synth = sirkit::synthesis;
    using Int = std::int64_t;
    const auto sum = [](std::span<const Int> a) {
        Int total = 0;
        for (Int x : a) total += x;
        return total;
    };
    const std::vector<std::vector<Int>> train{{}, {-3, -2}, {2, -4, 5}};
    const std::vector<std::vector<Int>> check{{7, -1, 3}};
    const auto fit = synth::synthesize_interval_monoid(sum, train, check);
    if (!fit) return 1;
    synth::with_interval_monoid(fit->kind, []<class M> {
        auto left = M::op(M::lift(4), M::lift(-2));
        auto right = M::lift(7);
        std::cout << M::extract(M::op(left, right)).value() << '\n'; // 9
    });
}
```

`fit` が空なら、学習に合う候補がないか、選んだ候補が照合に失敗しています。成功したら `fit->kind` を渡して集計方法を使います。例では左の区間 `{4, -2}` と右の区間 `{7}` をこの順につなぎます。ヘッダーを保存する場合は `synth::emit_interval_monoid_cpp(fit->kind)` が返す文字列をファイルに書きます。

## 候補の選び方と計算量

区間和、最小値、最大値、最大部分配列和（空の部分配列を許す場合と許さない場合）、同値の最長連続区間、括弧列の整合性を候補とします。括弧は開きを `1`、閉じを `-1` で表します。学習入力に合う候補のうち、小さい状態表現を優先して選びます。未使用入力では選んだ候補だけを照合します。一致すれば `empirically_verified`、未使用入力がなければ `unverified` です。

非負の配列だけでは、区間和と最大部分配列和の答えが同じです。最大部分配列和を探すなら、負の値だけの配列や、最大の区間が途中から始まる配列も学習に含めます。空区間での答えも候補によって異なります。

`with_interval_monoid(fit->kind, callback)` は選んだ型 `IntervalMonoid<K>` をテンプレート引数にしてコールバックを呼びます。この型の `e()`、`lift(x)`、`op(left,right)`、`extract(node)` はそれぞれ単位元、1要素の要約、要約の合成、答えの抽出です。C++23 では `sirkit::SegmentTree<typename M::Node, M::op, M::e>` に渡せます。 `emit_interval_monoid_cpp(kind)` はこれらの関数と `Node` を `sirkit_synthesized_interval` 名前空間に出力します。 [Sirkit のセグメント木](../Document/segment_tree.md)

生成したヘッダーの冒頭には、[生成元](include/sirkit/synthesis/monoid.hpp)、生成関数名、選択した規則が記録されます。例えば `IntervalMonoidKind::max_subarray` なら、次の呼び出しで同じバージョンのライブラリからヘッダーを再生成できます。

```cpp
using namespace sirkit::synthesis;
std::cout << emit_interval_monoid_cpp(IntervalMonoidKind::max_subarray);
```

この関数は指定した規則に対応する固定の C++ テンプレートをローカルで出力します。生成 AI は呼び出しません。規則を選ぶまでの過程も再現したい場合は、愚直解や学習用・照合用の配列を保存してください。

上の例に `#include "DataStructure/Segment_Tree.cpp"` を追加し、`main` の末尾に次を入れて C++23 でビルドします。

```cpp
const std::vector<Int> input{4, -2, 7};
synth::with_interval_monoid(fit->kind, [&]<class M>() {
    std::vector<typename M::Node> leaves;
    for (const auto value : input) leaves.push_back(M::lift(value));
    sirkit::SegmentTree<typename M::Node, M::op, M::e> tree(leaves);
    const auto answer = M::extract(tree.prod(1, 3));
    std::cout << answer.value() << '\n'; // [1, 3) の和は5
});
```

最大部分配列は左側だけ、右側だけ、境界をまたぐ場合のいずれかです。最後の場合は左の最大接尾辞と右の最大接頭辞をつなげば得られるので、区間の総和と合わせてこの4項目を要約に持てば連結後の要約を求められます。ほかの候補でも各合成式は連結後の要約を返します。そのため、有効な要約の範囲では連結と同じ結合則が成り立ち、空区間の要約が単位元になります。整数の和を使う操作では中間値を含めて `int64_t` に収まることが前提です。

要約の各操作は定数時間です。候補数を `K`、全サンプルの要素数を `A` とすると、探索では高々 `O(KA)` 回の要約操作を行います。オラクルやサンプルの重複判定の費用は別です。 [AutoLifter の論文](https://arxiv.org/abs/2202.12193)
