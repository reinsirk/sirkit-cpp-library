# 手元でライブラリの性能を測る

個々の操作にかかる時間はGoogle Benchmarkで測ります。プログラムの起動や入出力も含めて調べる場合は、[Verifyプログラムの測定手順](#verifyプログラム全体を測る)に進んでください。

## Google Benchmarkでライブラリ本体を測る

ここでは、木の2頂点の最近共通祖先（LCA）を求めるライブラリを例にします。

LinuxでCMake 3.24以降とC++23対応のC++コンパイラを用意し、このリポジトリのルートで次のコマンドを実行します。初回の設定時に、CMakeが[Google Benchmarkの公式リポジトリ](https://github.com/google/benchmark)からバージョン1.10.0を取得します。

```sh
cmake -S Benchmarks -B .sirkit-local/benchmarks/lca -DCMAKE_BUILD_TYPE=Release
cmake --build .sirkit-local/benchmarks/lca --parallel --target sirkit_benchmarks
cpu=12
taskset -c "$cpu" .sirkit-local/benchmarks/lca/sirkit_benchmarks \
  --benchmark_min_warmup_time=0.1 --benchmark_repetitions=7 \
  --benchmark_context="logical_cpu=$cpu,revision=$(git rev-parse HEAD)" \
  --benchmark_out=.sirkit-local/benchmarks/lca/result.json \
  --benchmark_out_format=json
```

`cpu=12` の `12` は、測定に使う論理CPUの番号に置き換えます。対象を絞るには `--benchmark_filter='LcaQuery/balanced'` のように指定します。測定できるケースの一覧は `--benchmark_list_tests` で確認できます。

- **LcaBuild** は、辺の一覧から `LCA` オブジェクトを1回構築する時間を測ります。構築時のメモリ確保を含み、オブジェクトの破棄は除きます。
- **LcaQuery** は、構築済みの `LCA` に同じ順序で頂点対を繰り返し渡し、`get(u, v)` 1回あたりの時間を測ります。コンパイラの最適化で計算が省かれないように、戻り値を足し合わせます。

鎖と平衡二分木のそれぞれについて、頂点数が4,096と524,288の場合を測ります。辺や頂点対の生成、別の方法で求めた正解との照合、入出力にかかる時間は除きます。`result.json` には各回のCPU時間、中央値、コンパイラのバージョン、`Graph/LCA.cpp` のSHA-256、入力検査の設定が入ります。

既定では入力検査が有効です。検査を省いて測るには、別のビルドディレクトリを用意し、CMakeの設定時に `-DSIRKIT_BENCHMARK_SKIP_RUNTIME_CHECKS=ON` を追加します。複数の版を比較するときは、CPU、コンパイラ、ビルド設定、入力検査の有無をそろえます。

## Verifyプログラム全体を測る

LinuxでPython 3.11以降、Git、C++23対応のGCCを用意し、このリポジトリのルートで次のコマンドを実行します。ここでは小さな入力でFenwick Treeの動作を確認します。

```sh
python3 Scripts/create_performance_reference.py --compiler g++ \
  --library DataStructure/Fenwick_Tree.cpp --quick
```

代表的な規模で測るには `--quick` を外します。`--library` は複数指定でき、省略すると全ライブラリを測ります。

Library Checkerの通常規模のケースは、固定したリビジョンの公式データから生成します。公式データの取得時にはネットワーク接続が必要です。繰り返し測る場合は `--cache ../sirkit-performance-cache` のようにリポジトリ外の保存先を指定すると、取得・生成したデータを再利用できます。

測定に使うCPUを固定するには、`--cpu` に論理CPUの番号を指定します。再測定では同じCPU、コンパイラ、コンパイル設定を使います。AtCoderのGCC設定を使う場合は `--compile-profile atcoder` を追加します。

### 測定結果の読み方

測定が終わると、`.sirkit-local/performance/` 以下にある結果の保存先が表示されます。

- `summary.md` で入力の規模と実行時間の中央値を確認できます。`CPU ms` はVerifyプログラムが使ったCPU時間、`wall ms` は起動と入出力を含む経過時間です。
- `result.json` に各回の時間、測定条件、入力と出力のSHA-256を、`reference.json` にコミットSHAと実行オプションを保存します。

改修の前後でプログラム全体の実行時間を比べるには、[性能退行の検査](ci_quality.md#性能退行の検査)を参照してください。
