# オラクルの並列評価

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/oracle_batch.hpp) · [テスト](tests/oracle_batch.cpp)

複数の入力に対して同じ関数を実行し、入力順に答えを受け取ります。この関数だけでも使えます。

```text
evaluate_oracle_batch(inputs, oracle, options = {})
    -> std::vector<OracleResult>
```

- `inputs` は読み取り専用の `std::span<const T>` です。二乗の例では整数の配列を `std::span<const int>` に変換します。
- `oracle` は1件の入力を受け取って答えを返す関数です。答えが `int` なら戻り値は `std::vector<int>` です。
- `options` は `OracleBatchOptions` です。`threads` に1以上のスレッド数、`max_inputs` に入力件数の上限（既定100万）を指定します。

## テンプレートの設定

[初回設定](README.md#cmake-の初回設定)の後、`Auto/work/oracle_batch/oracle_batch_generate.cpp` を編集します。[原本](template/oracle_batch/oracle_batch_generate.cpp)では、長さ `n` の二進文字列のうち、隣り合う `1` がないものを数えます。

- `max_n = 16` は答えを用意する最大の `n` です。0から16までの17件をビルド時に計算します。原本は64ビット整数を使って各長さで `2^n` 通りを調べるため、`max_n < 64` の範囲で、時間内に処理できる値を選びます。
- `brute` は `oracle` に渡す関数です。0から `max_n` までの各 `n` について `std::uint64_t` で答えを返します。
- `threads = 2` はテンプレートで指定するスレッド数です。1にすると入力順に1件ずつ計算します。

[解答側](template/oracle_batch/oracle_batch_solution.cpp)では、生成済みの表から `answers.at(n)` で答えを取り出します。表の範囲を超えると `std::out_of_range` になるので、問題の入力上限に合わせて `max_n` を指定します。

## オプション

`evaluate_oracle_batch` の第3引数に `OracleBatchOptions` を渡します。例えば、テンプレートのスレッド数を使い、入力が17件を超えたら止めるには、`main` 内の `answers` を求める箇所を次のように書き換えます。

```cpp
sirkit::synthesis::OracleBatchOptions options;
options.threads = threads;
options.max_inputs = 17;
const auto answers = sirkit::synthesis::evaluate_oracle_batch(
    std::span<const unsigned>(inputs), brute, options);
```

### `threads`　同時に評価するスレッド数（既定値 1）

呼び出し元のスレッドも含め、入力件数と指定値の小さい方まで使います。0を指定すると、空入力でも `std::invalid_argument` になります。2以上にするときは、同じ関数を複数のスレッドから同時に呼べるようにします。例えば、計算途中の値は各呼び出しのローカル変数に置きます。

### `max_inputs`　1回に渡せる入力件数（既定値 1,000,000）

テンプレートの入力件数は `max_n + 1` です。上限を超えると計算を始める前に `std::length_error` になります。例えば `max_n = 16` で `max_inputs = 16` とすると1件足りません。上限を17以上に増やすか、入力を分けて呼び出します。入力が空なら、上限が0でも空のベクトルを返します。

## 入力順に二乗の値を受け取る

```cpp
#include <sirkit/synthesis/oracle_batch.hpp>
#include <array>
#include <iostream>
#include <span>

int main()
{
    const std::array values{3, -2, 5};
    const auto answers = sirkit::synthesis::evaluate_oracle_batch(
        std::span<const int>(values), [](int x) { return x * x; }, {.threads = 2});
    for (int y : answers) std::cout << y << '\n'; // 順に 9, 4, 25
}
```

## スレッド数と例外

複数のスレッドで実行すると、空いたスレッドが次の入力を受け取ります。戻り値の並び順は元の入力順です。例外が複数あれば、入力順で最初の例外を再送出します。同じバッチのほかの呼び出しは、例外が出たあとも進む場合があります。

`oracle_threads` は線形 DP の復元、疎補間の学習評価、増分処理のサンプル照合で使えます。線形 DP は基底行を順に選び、行ごとに未照会の語を並列に評価します。疎補間は学習点を小分けにして並列に評価します。どちらも、次のまとまりの評価に同じワーカーを使います。正常に完了したときの照会数と保証は、スレッド数によらず同じです。

`-DSIRKIT_AUTO_BENCHMARKS=ON` で作る `auto_bench_oracles` は、同じ線形 DP を1・2・4スレッドで復元します。1回の照会が短い場合は、入力の受け渡しや同期の時間が計算時間を上回ることがあります。
