# 配列の自動DP

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/array_dp.hpp) · [生成プログラム](template/array_dp/array_dp_generate.cpp) · [テスト](tests/array_dp.cpp)

短い整数配列の答えを返す関数から、配列を先頭から順に読むDPを推定します。状態数の上限は不要です。各位置に複数の値があるときは、同じ位置の値を `std::array` にまとめます。

[生成プログラム](template/array_dp/array_dp_generate.cpp)の `domain` で、配列の各要素が取り得る値を指定します。テンプレートの既定値は `synth::finite_values({0, 1, 2, 3, 4})` です。

- 値が 0、1、2 のいずれかに限られるなら、[finite_values](#finite_values) にその3つを列挙します。次数の指定も推定も不要です。
- 値の範囲が広く、足し算や掛け算で状態を更新できるなら、[polynomial_values](#polynomial_values) を使います。引数を省くと次数を自動で推定します。

どちらの方法でも、現在の要素を固定したときに、更新後の状態を更新前の状態の線形結合で表せる必要があります。定数を足す場合は、常に1を保持する成分を状態に含めて考えます。

## finite_values

```cpp
const auto domain = synth::finite_values({0, 1, 2});
```

0、1、2 にそれぞれ別の状態遷移を割り当てます。例えば「1 のときだけカウントを増やす」など、値ごとに処理を自由に変えられます。負数や飛び飛びの値も `synth::finite_values({-1, 0, 5})` のように指定できます。

候補は重複のない1〜256個の符号付き64ビット整数です。候補にない値は評価できません。2列なら `synth::finite_values<2>({{1, 2}, {3, 4}})` のように、使える組をすべて指定します。この例では組 `{1, 4}` は使えません。

## polynomial_values

```cpp
const auto domain = synth::polynomial_values(); // 1列の次数を自動推定
```

次数は、**1回の状態更新で、今読んだ要素 `x` が何乗まで現れるか**を表します。例えば配列の全要素の積は長さに応じて項の次数が増えますが、更新式 `dp *= x` に出てくる `x` は1次です。

| 更新式の例 | 今の要素の次数 | 次数を指定する場合 |
| --- | --- | --- |
| `dp += 1` | 0次 | `polynomial_values(0)` |
| `dp = x * dp + 1` | 1次 | `polynomial_values(1)` |
| `dp += x * x` | 2次 | `polynomial_values(2)` |
| `dp += x * y`（2列） | 各列で1次 | `polynomial_values<2>({1, 1})` |

`x` を読んだときの遷移行列を M(x) とします。`polynomial_values(1)` では、0 と 1 に対する遷移から、他の値の遷移も M(x) = M(0) + x × (M(1) − M(0)) で求めます。2次なら 0、1、2 の3点を使います。`finite_values({0, 1, 2})` と違い、3 や −1 も評価できます。

2列の次数を自動で推定するには `synth::polynomial_values<2>()` を使います。各列の次数を1に指定した場合は、各列の値が 0、1 のいずれかである4通りの組から推定します。各列の次数は法未満で、各次数に1を足した数の積は256以下にします。

**比較や大小関係で処理が分かれる式は、低次の多項式で表せない場合があります。** 例えば「値が正なら1、そうでなければ0」は0と1では恒等関数と同じですが、2に対する答えが違います。値が限られるなら `finite_values` を使ってください。

## recover_array_dp

```cpp
const auto result = synth::recover_array_dp<Field>(
    domain, brute, {.max_query_length = max_length});
```

`synth` は `sirkit::synthesis` の別名です。`Field` はテンプレートで使う `sirkit::ModInt998244353` など、素数を法とする型です。`brute` は空配列を含む短い配列から `Field` の答えを返します。

推定したDPは `result.automaton.evaluate(a)` で評価できます。状態数は `result.automaton.state_count()`、愚直解を呼んだ回数は `result.oracle_calls`、最長の配列の要素数は `result.maximum_query_length` で確認できます。

次数を省略した場合は、各列で0次から `options.max_degree` までを候補にします。全列の次数の合計が小さい順に試し、最初に検算を通った候補を採用します。採用した次数は `result.automaton.domain().widths()[i] - 1` で確認できます。`i` は0から始まる列番号です。上限まで試しても答えが一致しない場合は `std::domain_error` が発生します。

## オプション

`array_dp_generate.cpp` の呼び出しを次のように変更できます。

```cpp
synth::ArrayDpOptions options;
options.max_query_length = 8;
options.verification_queries = 32;
options.max_degree = 3;
const auto result = synth::recover_array_dp<Field>(domain, brute, options);
```

- `max_query_length`（既定値12）は愚直解へ渡す配列の最大要素数です。テンプレートでは `max_length` で8に設定します。生成したDPの入力長には影響しません。
- `max_oracle_calls`（既定値1,000,000）は愚直解を呼ぶ回数の上限です。次数の自動推定では、すべての候補と検算で呼んだ回数を合計します。
- `oracle_threads`（既定値1）は学習中に愚直解を並列実行するスレッド数です。共有データを書き換える場合は1のままにします。
- `verification_queries`（既定値16）は多項式の補間に使わなかった値も交えて検算する回数です。次数を指定した場合は0にするとこの検算を省きます。負の値も渡すので、愚直解の添字に入力値を直接使わないでください。
- `seed`（既定値0）は検算用の乱数の種です。同じ条件で再現するときは固定します。
- `max_degree`（既定値8）は自動推定で試す各列の次数の上限です。0なら定数だけを試します。次数を指定した場合や `finite_values` では使いません。

次数の自動推定では `max_query_length` と `verification_queries` を両方とも1以上にします。どの候補も同じ追加検算用の配列で確かめます。

検算で答えが食い違ったら、次数、状態の更新式、愚直解が負数でも正しく動くかを確認してください。検算に成功しても、全入力での正しさは保証されません。

## render_array_dp_header

```cpp
synth::render_array_dp_header(argc, argv, result.automaton);
```

推定したDPの初期値、係数、最終出力の重みを [array_dp.hpp.in](template/array_dp/array_dp.hpp.in) に埋め込みます。CMake がひな形のパスを渡し、出力をヘッダーに保存します。解答側の `sirkit_synthesized::ArrayItem` は、1列なら `std::int64_t`、K列なら `std::array<std::int64_t, K>` です。

## 使用例

[初回設定](README.md#cmake-の初回設定)の後、`Auto/work/array_dp` で作業します。提出するのは `build/array_dp_submit.cpp` です。生成された関数は `sirkit_synthesized::array_evaluate(a)` です。

### 0、1、2 のうち 1 だけを数える

`array_dp_generate.cpp` の `domain` から `brute` までを次のように変更します。

```cpp
const auto domain = synth::finite_values({0, 1, 2});
using Item = decltype(domain)::value_type;
constexpr std::size_t max_length = 8;

Field brute(std::span<const Item> a)
{
    Field count = 0;
    for (const auto x : a)
        if (x == 1) ++count;
    return count;
}
```

```sh
cmake --build build
printf '5\n1 2 0 1 1\n' | ./build/array_dp
```

1 は3個あるので、出力は `3` です。

### 全連続区間の積を足す

テンプレートを変更せずにビルドする例です。

```sh
cmake --build build
printf '3\n2 3 4\n' | ./build/array_dp
```

答えは 2 + 3 + 4 + 2×3 + 3×4 + 2×3×4 = 51 です。愚直解は左右の端を全探索します。一方、右端が今の位置にある区間の積の総和は `end = (end + 1) * x` で更新できます。前の区間を伸ばす場合と、今の要素だけの区間を作る場合を合わせた式です。

5以上の値や負数も扱うには、テンプレートの `domain` を `const auto domain = synth::polynomial_values();` に置き換えます。この例では、現在の値 `x` の次数を1と推定します。

### 2列の積を足す

`array_dp_generate.cpp` の `domain` から `brute` までを次のように変更します。

```cpp
const auto domain = synth::polynomial_values<2>();
using Item = decltype(domain)::value_type;
constexpr std::size_t max_length = 8;

Field brute(std::span<const Item> a)
{
    Field sum = 0;
    for (const auto &[x, y] : a)
        sum += Field(x) * Field(y);
    return sum;
}
```

解答側は標準で位置ごとに2値を読みます。`2 3 4 5 6` なら長さ2で、答えは 3×4 + 5×6 = 42 です。配列 A、B が別々に入力される場合は、解答側で全要素の `a[i][0]` を読んでから全要素の `a[i][1]` を読みます。

## 推定の仕組み

有限個の値や組に1バイトずつ記号を割り当て、[自動DP](weighted_automaton.md#復元の仕組みと計算量)で記号ごとの状態遷移を求めます。多項式の場合、次数 D 以下の多項式は異なる D + 1 点の値で決まります。この性質を遷移行列の各成分に使うことで、学習に使わなかった整数でも状態を更新できます。

長さを N、状態数を R、列数を K、学習に使う値や組の種類数を M とします。有限集合の場合は各要素を候補から線形探索し、1つの遷移行列を掛けるので評価時間は O(N × (MK + R²) + R) です。多項式の場合は各要素について M 個の重みを作り、最大 M 個の行列を使うので O(N × (K + M + MR²) + R) です。学習に使う記号が増えると、短い配列だけでも組み合わせが急増します。まずは小さい次数から試してください。
