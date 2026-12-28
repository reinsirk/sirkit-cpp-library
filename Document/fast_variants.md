# 通常版と速度優先版

通常版は入力検査が既定で有効です。ライブラリを貼り付ける前に `#define SKIP_RUNTIME_CHECKS` と書くと、対象の検査を省けます。

速度優先版は競技プログラミングの提出向けです。通常版で `SKIP_RUNTIME_CHECKS` を定義したときに省かれる検査を生成時に取り除き、11ファイルではメモリ管理も変更した専用実装を使います。速度の差はライブラリ・入力・処理系によって変わり、条件によっては通常版と同程度か、それより遅くなることもあります。

| 対応コンパイラ | 通常版 | 速度優先版 |
| --- | --- | --- |
| 共通 | [Variants/Portable](../Variants/Portable) | [Fast共通版ZIP](https://github.com/reinsirk/sirkit-cpp-library/releases/latest/download/sirkit-cpp-library_fast_portable.zip) |
| GCC専用 | [Variants/GCC](../Variants/GCC) | [Fast GCC版ZIP](https://github.com/reinsirk/sirkit-cpp-library/releases/latest/download/sirkit-cpp-library_fast_gcc.zip) |
| Clang専用 | [Variants/Clang](../Variants/Clang) | [Fast Clang版ZIP](https://github.com/reinsirk/sirkit-cpp-library/releases/latest/download/sirkit-cpp-library_fast_clang.zip) |
| MSVC専用 | [Variants/MSVC](../Variants/MSVC) | [Fast MSVC版ZIP](https://github.com/reinsirk/sirkit-cpp-library/releases/latest/download/sirkit-cpp-library_fast_msvc.zip) |

共通版はGCC・Clang・MSVCを対象に、処理系による分岐を保持します。専用版は対象の処理系で成立しない分岐を取り除き、CPU・コンパイラのバージョン・利用側の設定に依存する条件を保持します。MSVCではGNU系の128ビット整数やSIMD拡張に対する標準C++の代替処理を使います。

同じライブラリはプログラム全体で一つの版と設定にそろえます。`Algorithm`・`DataStructure`などにあるファイルが原本です。

## 速度優先版で残る検査

速度優先版のライブラリ本体は、`SKIP_RUNTIME_CHECKS` を定義済みとして条件分岐を処理し、対象の入力検査と検査専用の状態を省いて生成します。専用実装がないライブラリは、同じコンパイラ向けの通常版でこのマクロを定義した場合と同じ処理を使います。配布ファイル自体はこのマクロを定義しないので、同じ翻訳単位に貼る通常版は利用者側のマクロ設定に従います。

速度優先版の `template.cpp` では `#define SKIP_RUNTIME_CHECKS` を定義し、貼り付けたコードにも適用します。配布用の通常版のテンプレートでは、この定義を省きます。速度優先版の単独提出用Verifyソースにも、このマクロを付けています。

検査の範囲は実装ごとに異なります。たとえば Fraction のゼロ除算や結果の表現範囲、Dijkstra の有限距離と無限大を表す値の衝突、NTT の対応する変換長などの保護と例外は速度優先版にも残ります。二部マッチングの処理量の上限も残ります。BinaryTrieの専用実装では、仮想ノード数の管理と容量検査も省きます。

## 速度優先版のメモリ管理と所有権

| 対象 | 領域・破棄の扱い |
| --- | --- |
| BinaryTrie | ノード・ID用ブロックとID配列の領域は破棄時も解放しない。削除した枠は内部で再利用する。コピー・ムーブ不可。 |
| Node | shared_ptrではなくNode*。共通プールや連続領域から確保し、個別には解放しない。 |
| Fenwick・Segment・Lazy Segment Tree、Wavelet Matrix | 主要配列に `FastBuffer` を使う。成長時の旧領域と最後の領域で、格納値の破棄と領域の解放を省く。clear・縮小は論理件数だけを減らす。 |
| Implicit Treap | ノード配列に `UnreleasedVector` を使う。成長・代入・clearは通常のvectorと同じ。オブジェクトの破棄では最後の領域と格納値の破棄を省く。 |
| Aho–Corasick | GCC専用版と共通版をGCCで使う場合は、対象配列に `UnreleasedVector` を使う。Clang・MSVC専用版と共通版をClang・MSVCで使う場合は `FastBuffer` を使う。各方式の解放の扱いは上の2行と同じ。 |
| Persistent Segment Tree | 状態本体を解放しない。reset・clear・上書き代入では旧状態を残す。各ノードvectorの成長時は旧領域を回収する。 |
| HashMap・HashSet | eraseでは値を破棄する。clearは配列を再利用し、表の破棄では最後の配列を解放しない。どちらも登録値の破棄を省く。再配置では旧配列を解放し、移動・コピー後の旧値のデストラクタは省く。 |

これらの保持領域はプロセス終了まで累積します。専用実装の対象外のライブラリや配列では、通常版の所有方式を維持します。格納値のデストラクタによる副作用や資源回収を必要とする用途、何度も作り直してメモリを回収したい用途には通常版を使います。

専用実装は、入力が有効であり、確保・構築・演算が成功することを前提とします。メモリの確保時や、利用者が渡した関数の呼び出し時に例外が発生することはあります。例外時の復元処理は実装によって異なります。たとえばPersistent Segment Treeは、構築・更新の途中で例外が起きたときに、追加したノードを取り除きます。

## 型と容量に関する注意点

BinaryTrieではキー・XORマスク・順位・空集合への照会の前提を守ります。NODESは実ノード数とID枠数それぞれの確保上限で、通常版の仮想二分ノード数の管理・上限検査は行いません。各件数をsize_typeへ収めることも利用側の責任です。`SIRKIT_FAST_TRIE_INLINE_IDS`を貼り付け前に定義すると最大32個のID枠を内蔵しますが、IDなしの用途でもオブジェクトが大きくなります。

速度優先版では `Node::n` も生ポインタです。通常版の `node->n.get()` は `node->n` に、`node->n.reset()` は `node->n = nullptr` に書き換えます。`clear_chain` は先頭のポインタに `nullptr` を代入するだけです。プールは単一スレッド専用で、取得済みのアドレスを保ちます。循環の検出・切断は使えますが、長さ・末尾・複製・逆転は循環なしが前提です。

表や配列をコピーできる場合、コピーを変更しても元の内容は変わりません。Implicit Treap、Aho–Corasick、HashMap、HashSetのムーブ元は空になり、再利用できます。自分自身へのムーブ代入は例外です。Persistent Segment Treeのムーブ元に対しては、通常版と同じく破棄と代入だけが可能です。その他の利用条件は各ソースファイルの冒頭で確認してください。

## 生成と検証

リポジトリを取得した直後は、次のコマンドで速度優先版を生成できます。通常版の原本を変更した場合は、[開発時の生成手順](development.md#最適化)で通常版と速度優先版の両方を更新してください。

```sh
python3 Scripts/generate_release_variants.py
```

このコマンドはコンパイラ別の通常版と提出用コードを照合し、速度優先版を `Fast/` に出力します。速度優先版を修正するときは通常版の原本か [専用生成器](../Scripts/generate_fast_sources.py)を変更します。複数ライブラリの連結には[結合ツール](bundling.md)を使えます。

各PRで全8版の単独ビルドと動作を検査します。実行条件は[CIの品質検査](ci_quality.md)を参照してください。
