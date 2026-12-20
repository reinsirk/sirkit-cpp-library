# 二分ヒープの上位 k 個を選択

親の値が子以下の二分木から、小さいほうの k 個を**順不同**で返します。同じ値を持つ別の頂点も1個ずつ数えます。ヒープがすでにある場合や、子を必要なときだけ生成できる場合に使います。

## heap_select_indices(heap, k, less = {})

`heap` は `size()` と添字で値を参照できる配列です。根が0、頂点 i の子が 2i+1 と 2i+2 の順に格納します。戻り値は `std::vector<std::size_t>` で、選んだ頂点の添字が入ります。入力の並びは変えません。

```cpp
const std::vector<int> heap{1, 3, 2, 9, 4};
auto ids = sirkit::heap_select_indices(heap, 3);
// 選ばれる添字は 0, 1, 2。値は 1, 3, 2 で、出力順は未規定。
```

`std::make_heap` の既定の比較で作った最大ヒープには `std::greater<>{}` を渡します。最小ヒープを作るなら `std::make_heap` のほうに `std::greater<>{}` を指定してください。

## heap_select_k(root, k, children, less = {})

`root` は根を表す値です。戻り値は根と同じ型の要素を並べたベクターです。`children(node, emit)` は左右の子があれば、それぞれについて呼び出し中に1回ずつ `emit(child)` を実行します。葉では何も呼びません。

```cpp
auto values = sirkit::heap_select_k(1, 4, [](int v, auto emit) {
    if (v <= 50) emit(2 * v);
    if (v < 50) emit(2 * v + 1);
});
// 1 から 100 までの暗黙の木から {1, 2, 3, 4} を選ぶ。
```

どちらも `k` は `std::size_t` です。0個なら空、頂点数を超えた場合は全件を返します。`less(a,b)` は a を b より優先する場合に真を返す狭義弱順序です。すべての辺で `less(子,親)` が偽になるようにしてください。検査有効時に生成中の順序違反や3個目の子を検出すると `std::invalid_argument` を送出します。未訪問の部分は検査しません。

子の取得・比較・値のコピーが定数時間なら時間・補助領域は O(k+1) です。入力をヒープにする時間や結果をソートする時間は含みません。

## 実行時間を重視するとき

手元の Core i9-14900K と GCC 15 で、ランダムな200万要素のヒープから25万個を選んだ例では、優先度付きキューが約28 ms、この実装が約128 ms でした。順不同でよくても、対象の規模で両方を比較してから選んでください。

[実行例](../Examples/heap_selection_example.cpp) · [Verify（ABC123 D）](https://atcoder.jp/contests/abc123/tasks/abc123_d) · [アルゴリズム解説](algorithms/heap_selection.md)
