# 区間・増分・貪欲法の合成

愚直解の出力を使い、区間の要約、窓の更新式、整列規則を選びます。各機能は探索する式や比較規則を限定しています。学習に使った入力と照合用の入力を分け、候補が照合に失敗した場合は成功として返しません。

| 目的 | マニュアル |
| --- | --- |
| 隣り合う区間の答えをまとめる | [区間モノイド](monoid.md) |
| 要素を追加・削除しながら集計する | [窓の増分処理](incremental.md) |
| 要素の順序を最適化する | [貪欲な整列規則](greedy.md) |
| 愚直解を複数スレッドで動かす | [オラクルの並列評価](oracle_batch.md) |

## デモで入力と結果を確認する

[Auto の使い方](README.md)の手順で `auto_synthesis` をビルドし、リポジトリのルートで実行します。

```sh
Auto/build/auto_synthesis
Auto/build/auto_synthesis --emit-monoid > interval_monoid.hpp
```

生成した `interval_monoid.hpp` の先頭で、生成関数と選ばれた規則名を確認できます。[同じ規則からヘッダーを再生成する方法](monoid.md)も参照してください。

1行目の `Maximum subarray sum: 7` は、`{-7, 3, 4, -2}` の最大部分配列和です。デモは空配列、負の値だけの配列、正負の値が混ざる配列で、愚直解と同じ答えを出す合成規則を探します。最後に学習に使っていない配列で答えを照合します。

自分の区間集計を試すときは、デモの `interval_oracle` を自分の愚直解に置き換え、`intervals` と `interval_holdout` を用意します。生成した `interval_monoid.hpp` を使う場合は、`sirkit_synthesized_interval` にある `lift` で各要素を要約し、`op` でつなぎ、`extract` で答えを取り出します。窓の集計はデモの `sum`、並べ方の目的値は `completion_cost` が愚直解に当たります。 [デモのソース](examples/synthesis.cpp)

## デモを自分の問題に書き換える

次の表の変数名は [デモのソース](examples/synthesis.cpp) と共通です。まず答えを計算する関数を書き、学習用と照合用に別々の入力を用意します。答えの一覧は関数を呼んで Auto が作ります。

| 呼び出し | 第1引数 | 第2引数 | 第3引数 |
| --- | --- | --- | --- |
| `synthesize_interval_monoid(interval_oracle, intervals, interval_holdout)` | 1区間から最大部分配列和を求める関数 | 学習する区間の一覧 | 別の区間の一覧 |
| `synthesize_incremental<Field>(batches, batch_holdout, sum)` | 学習する窓の一覧 | 別の窓の一覧 | 1つの窓の総和を返す関数 |
| `synthesize_greedy_order<2>(pairs, schedule_holdout, completion_cost)` | 前後を入れ替えて比べる仕事のペアの一覧 | 照合用の仕事列の一覧 | 仕事列をその順で処理したときの費用を返す関数 |

いずれも第4引数の `options` は省略できます。窓の例で `{{2, 4, 6}}` は長さ3の窓が1件、`{{2}, {4}, {6}}` は長さ1の窓が3件です。前者の3要素を空の窓に順に追加してから`slide(8)` を呼ぶと先頭の2が抜け、窓は `{4, 6, 8}`、総和は18になります。
