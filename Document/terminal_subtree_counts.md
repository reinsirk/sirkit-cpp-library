# 葉にできる頂点を指定して部分木を数える

木から空でない頂点集合を選び、選んだ頂点だけで連結になる場合を数えます。できた木の葉はすべて、あらかじめ許可した頂点でなければなりません。許可した頂点をすべて選ぶ必要はなく、葉以外にはどの頂点も使えます。

例えば赤の頂点だけを葉として許可すると、両端が赤の道も、葉がすべて赤の枝分かれした木も数えます。

## `TerminalSubtreeNode`

```text
struct TerminalSubtreeNode
{
    int parent;
    bool terminal;
};
```

頂点を親が子より先に来る順に並べ、0 始まりの添字を付けます。`parent` は列内の親の添字です。先頭が根で、根の `parent` は `-1` にします。`terminal` が真なら、その頂点を葉にできます。

## `count_terminal_subtrees`

```text
template <class Nodes>
    requires std::ranges::random_access_range<const Nodes> &&
             std::ranges::sized_range<const Nodes>
std::int32_t count_terminal_subtrees(
    const Nodes &nodes, std::int32_t mod = 998244353);
```

条件を満たす頂点集合の個数を `mod` で割った余りを返します。葉かどうかは選んだ木での次数で決まります。根でも次数が 1 なら葉です。1 頂点だけの木ではその頂点を葉とみなします。空列の答えは 0 です。

- `nodes` は長さを取得できるランダムアクセス列です。各要素に符号付き整数の `parent` と、真偽値に変換できる `terminal` があれば、独自の型も使えます。
- 根以外の頂点 $i$ では $0\le\mathtt{parent}<i$ が必要です。根または親の添字が不正なら `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると親の検査を省きます。
- `mod` は正の整数で、合成数も指定できます。0 以下なら `std::invalid_argument` を送出します。頂点数 $n$ が `INT32_MAX` を超えると `std::length_error` を送出します。この二つの検査は常に有効です。

時間と追加領域は $O(n+1)$ です。入力を変更せず、入力への参照も保持しません。

## 使用例

```cpp
using Node = sirkit::TerminalSubtreeNode;
const std::array star{Node{-1, false}, Node{0, true}, Node{0, true}, Node{0, true}};
assert(sirkit::count_terminal_subtrees(star) == 7);
assert(sirkit::count_terminal_subtrees(star, 6) == 1);
```

中心以外の 3 頂点を葉にできます。1 頂点だけ選ぶ場合が 3 通り、中心と葉を 2 個選ぶ場合が 3 通り、全頂点を選ぶ場合が 1 通りで、合計 7 通りです。

## 同じ木で指定を変える場合

[VirtualTree](virtual_tree.md) の `tree.build(terminals)` をそのまま渡せます。元の木で `terminals` に含まれる頂点だけを葉として許可した場合と答えは同じです。圧縮した辺の長さは計数に使いません。

元の木の頂点数を $N$、重複を含む指定数を $k$ とします。`VirtualTree` を $O(N+1)$ 時間・領域で構築した後は、圧縮木の構築と計数を合わせて 1 回あたり $O(k+1)$ 時間・追加領域です。指定が空なら 0 を返します。

[本体](../Graph/Terminal_Subtree_Counts.cpp)・[通常の木と圧縮木の使用例](../Examples/terminal_subtree_counts_example.cpp)・[AtCoder Verify](../Verify/current/submissions/terminal_subtree_counts.cpp)

[アルゴリズム解説](algorithms/terminal_subtree_counts.md)
