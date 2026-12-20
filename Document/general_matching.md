# 一般グラフの最大マッチング

`GeneralMatching`は、無向グラフから端点を共有しない辺を最大何本選べるか求めます。奇数閉路を含むグラフにも使えます。重みは扱いません。[本体](../Graph/General_Matching.cpp)・[使用例](../Examples/general_matching_example.cpp)を参照してください。

## API

### GeneralMatching

```text
explicit GeneralMatching(std::int32_t n = 0);
GeneralMatching(const GeneralMatching&);
GeneralMatching(GeneralMatching&& other) noexcept;
```

n頂点の空グラフを作ります。コピーは独立、ムーブ元は空です。

**制約:** 頂点数・入力構造・型の前提を満たすこと。空の構築も可能です。

**計算量:** O(N)時間・領域。コピーはO(N+M)、ムーブはO(1)。

### add_edge

```text
void add_edge(std::int32_t u, std::int32_t v);
```

無向辺を追加します。自己辺は無視し、多重辺は記録します。現在の対応は保ち、最大性を未確認にします。

**制約:** u,vは0..N-1。

**計算量:** 償却O(1)。再確保時は現在の記録辺数に比例します。

### solve

```text
std::int32_t solve();
```

現在のマッチングに含まれる辺の数を最大にし、その本数を返します。辺を追加した後も現在のマッチングから再開できます。

**制約:** 構築済みの入力が共通の前提を満たすこと。

**計算量**　頂点数を $n$、記録した辺数を $m$ として、最悪 $O(n+m\min(n,m))$ 時間、追加領域 $O(n+m)$ です。最大性が既知または完全対応なら $O(1)$ 時間です。

### solve_b

```text
std::vector<std::size_t> solve_b(std::span<const std::int32_t> limits) const;
```

頂点ごとに使える辺の本数が異なるときに使います。`limits[v]` は頂点 `v` で選んでよい辺の本数の上限です。全頂点で上限を守りながら、できるだけ多くの辺を選びます。上限まで使い切る必要はありません。すべて 1 なら通常の最大マッチングと同じ本数です。

返り値は `edges()` に対する 0 始まりの添字を昇順に並べた列です。各辺は高々 1 回選べます。同じ端点の辺も別々に選べます。自己辺は `add_edge` が無視するため添字を消費しません。最適解が複数ある場合はその一つを返します。

```cpp
sirkit::GeneralMatching graph(3);
graph.add_edge(0, 1);
graph.add_edge(0, 1);
graph.add_edge(1, 2);
const std::vector<std::int32_t> limits{2, 2, 0};
auto ids = graph.solve_b(limits); // {0, 1}
auto endpoints = graph.edges()[ids[0]]; // (0, 1)
```

頂点 2 の上限が 0 なので、最後の辺は選べません。残りの 2 本は両端の上限が 2 なので両方選べます。`solve()` の前後どちらでも呼べます。`mate` や `matching_size` など通常のマッチングの状態は変わりません。

**制約**　長さは頂点数 $n$、各要素は非負です。検査有効時、違反すると `std::invalid_argument` を投げます。辺数を $m$、各頂点の次数を $d_v$ として、補助頂点数 $2m+\sum_v\min(d_v,\mathrm{limits}[v])$ は `INT32_MAX` 以下です。超過は検査省略時も `std::length_error` です。

**計算量**　最悪 $O(n+m^2)$ 時間、追加領域 $O(n+m)$ です。貪欲に選んだ本数が上界に届くと $O(n+m)$ 時間で終わります。


一定の上限の下で一度だけ最大本数を求める場合は、[Gabow 法の一般 b-matching](general_b_matching.md) も使えます。こちらは自己辺を含む入力列に対して元の添字を返します。

### mate

```text
std::int32_t mate(std::int32_t vertex) const;
```

対応する相手の番号を返します。未対応なら-1です。

**制約:** 引数の頂点番号・添字は有効範囲内です。その他の前提は共通条件に従います。

**計算量:** O(1)。

### partners

```text
std::span<const std::int32_t> partners() const noexcept;
```

現在の全対応を読み取り専用spanで返します。

**制約:** なし。

**計算量:** O(1)。

### pairs

```text
std::vector<std::pair<std::int32_t, std::int32_t>> pairs() const;
```

u<vの対応辺をuの昇順に並べ、vectorで返します。

**制約:** なし。

**計算量:** O(N)時間・O(対応本数)領域。

### matching_size

```text
std::int32_t matching_size() const noexcept;
```

現在のマッチングの本数を返します。

**制約:** なし。

**計算量:** O(1)。

### is_maximum

```text
bool is_maximum() const noexcept;
```

現在のマッチングが最大と確認済みならtrueを返します。

**制約:** なし。

**計算量:** O(1)。

### is_perfect

```text
bool is_perfect() const noexcept;
```

全頂点に対応相手があればtrueを返します。

**制約:** なし。

**計算量:** O(1)。

### size

```text
std::int32_t size() const noexcept;
```

頂点数を返します。

**制約:** なし。

**計算量:** O(1)。

### empty

```text
bool empty() const noexcept;
```

頂点数が0ならtrueを返します。

**制約:** なし。

**計算量:** O(1)。

### edge_count

```text
std::size_t edge_count() const noexcept;
```

登録した元辺の数を返します。

**制約:** なし。

**計算量:** O(1)。

### edges

```text
std::span<const std::pair<std::int32_t, std::int32_t>> edges() const noexcept;
```

登録した元辺を追加順で返します。

**制約:** なし。

**計算量:** O(1)。

### reserve_edges

```text
void reserve_edges(std::size_t capacity);
```

指定件数を保持できる辺の記録容量を予約します。

**制約:** 指定件数は内部の容量上限以内です。

**計算量:** 再確保する場合は現在の保持要素数に比例します。

### clear_matching

```text
void clear_matching() noexcept;
```

辺を残してマッチングだけを消します。

**制約:** なし。

**計算量:** O(N)。

### clear_edges

```text
void clear_edges() noexcept;
```

頂点数と容量を残し、辺とマッチングを消します。

**制約:** なし。

**計算量:** 旧状態の破棄と新頂点の準備を含めO(旧N+旧M+新N)。

### reset

```text
void reset(std::int32_t n = 0);
```

旧状態を破棄し、指定頂点数の空グラフへ戻します。

**制約:** 頂点数・入力構造・型の前提を満たすこと。空の構築も可能です。

**計算量:** 旧状態の破棄と新頂点の準備を含めO(旧N+旧M+新N)。

### clear

```text
void clear();
```

領域を解放して空の状態へ戻します。

**制約:** なし。

**計算量:** 旧状態の破棄と新頂点の準備を含めO(旧N+旧M+新N)。

### swap

```text
void swap(GeneralMatching& other) noexcept;
void swap(GeneralMatching& a, GeneralMatching& b) noexcept;
```

保持するグラフ・結果・状態を交換します。

**制約:** なし。

**計算量:** O(1)。


```cpp
GeneralMatching graph(3);
graph.add_edge(0,1);
graph.add_edge(1,2);
graph.add_edge(2,0);
auto count = graph.solve(); // 1。
auto pairs = graph.pairs(); // 3辺のうちいずれか1辺。
```

## 対応と計算量

頂点番号は0..N-1で、頂点を左右に分けたり、端点の順序を指定したりする必要はありません。多重辺は記録に残しますが、マッチングでは同じ頂点対を区別しません。辺を追加しても現在のマッチングは有効ですが、最大かどうかは未確認になります。再びsolveを呼んでも本数は減りません。対応する相手は変わる場合があります。空グラフは最大かつ完全対応と扱います。

`solve()` は、対応を増やせる道を未対応点から探します。初期化後の探索 1 回は $O(M)$ 時間で、始点は辺を持つ頂点に限られます。頂点数 $N$、記録辺数 $M$ に対し、計算時間は $O(N+M\min(N,M))$、追加領域は $O(N+M)$ です。辺数が頂点数に比例するグラフなら最悪でも $O(N^2)$ 時間です。

件数・相手・span取得はO(1)、辺追加は償却O(1)、再確保はO(M)、pairsはO(N)時間・O(対応本数)領域。clear_matchingはO(N)、clear_edgesはO(N+M)。resetは旧データの破棄と新頂点の初期化を含み、所有領域とコピーはO(N+M)です。

## 所有・検査

コピーは独立、move元は0頂点・0辺・0対応、swapはO(1)です。辺追加・reset・コピー代入に失敗しても以前の内容を保ちます。solveは全作業領域を確保してから対応を変更するため、確保失敗時は辺・対応・最大性と既存spanを維持します。

partnersのspanはsolve・clear_matchingで値が更新され、reset・clear・代入・所有権移動で無効になります。edgesのspanは辺追加・予約・clear_edgesでも無効化し得ます。`SKIP_RUNTIME_CHECKS`で負の長さと頂点番号の検査を除き、内部の容量・添字保護は維持します。

出典・検証範囲は記録を参照してください。

## 構築・状態と補助型

### operator=

```text
GeneralMatching& operator=(const GeneralMatching& other);
GeneralMatching& operator=(GeneralMatching&& other) noexcept;
```

コピー／ムーブ代入し、自身への参照を返します。

**制約:** なし。

**計算量:** コピーは保持領域に比例します。旧状態の破棄費用を加えます。

[アルゴリズム解説](algorithms/general_matching.md)
