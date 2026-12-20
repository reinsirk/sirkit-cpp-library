# オラクルの並列評価

[Auto の一覧とビルド手順](README.md) · [実装](include/sirkit/synthesis/oracle_batch.hpp) · [テスト](tests/oracle_batch.cpp)

複数の入力に対して同じ関数を実行し、入力順に答えを受け取ります。この関数だけでも使えます。

```text
evaluate_oracle_batch(inputs, oracle, options = {})
    -> std::vector<OracleResult>
```

- `inputs` は読み取り専用の `std::span<const T>` です。下の例では整数の配列を `std::span<const int>` に変換します。
- `oracle` は1件の入力を受け取って答えを返す関数です。答えが `int` なら戻り値は `std::vector<int>` です。
- `options` は `OracleBatchOptions` です。`threads` に1以上のスレッド数、`max_inputs` に入力件数の上限（既定100万）を指定します。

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

既定は `threads = 1` です。0 を指定すると `std::invalid_argument`、入力件数が上限を超えると `std::length_error` になります。複数スレッドでは、空いたスレッドから次の入力を取り出します。戻り値の並び順は元の入力順です。例外が複数あれば、入力順で最初の例外を再送出します。同じバッチのほかの呼び出しは、例外が出たあとも進む場合があります。並列化はコールバックが同時呼び出しに対応し、同じ入力から常に同じ値を返す場合にだけ指定してください。

`oracle_threads` は線形 DP の復元、疎補間の学習評価、増分処理のサンプル照合で使えます。線形 DP は基底行を順に選び、行ごとに未照会の語を並列に評価します。疎補間は学習点を小分けにして並列に評価します。どちらも、次のまとまりの評価に同じワーカーを使います。正常に完了したときの照会数と保証は、スレッド数によらず同じです。

`-DSIRKIT_AUTO_BENCHMARKS=ON` で作る `auto_bench_oracles` は、同じ線形 DP を1・2・4スレッドで復元します。1回の照会が短い場合は、入力の受け渡しや同期の時間が計算時間を上回ることがあります。
