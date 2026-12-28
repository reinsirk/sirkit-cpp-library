# 木上の Mo 法

固定された木のパスをまとめて調べます。パスに頂点や辺を1個加える操作と、1個取り除く操作が書ける場合に使えます。[本体](../Graph/Tree_Mo.cpp)

## `TreeMo`

```text
TreeMo(int n, std::span<const std::pair<int, int>> edges, int root = 0);
std::size_t size() const noexcept;
```

$0$ 始まりの無向木を渡します。各無向辺は1回だけ渡し、辺番号は入力順です。$0\le n\le 2^{30}-1$ とします。空の木の根は 0 です。$B=\lceil n/32\rceil$ として構築は $O(n+B\log(B+1))$ 時間・領域です。`size` は頂点数を $O(1)$ で返します。

## `run`・`run_edges`

```text
template <class Add, class Erase, class Answer>
void run(std::span<const std::pair<int, int>> queries, Add&& add, Erase&& erase,
         Answer&& answer, std::int32_t block_size = 0) const;
template <class Add, class Erase, class Answer>
void run_edges(std::span<const std::pair<int, int>> queries, Add&& add, Erase&& erase,
               Answer&& answer, std::int32_t block_size = 0) const;
```

`queries` は頂点対の列です。`run` の `add` と `erase` は頂点番号（`int`）、`run_edges` では辺番号（`std::size_t`）を受け取ります。集計がパスと一致した時点で `answer` を呼び、元の照会番号（0 始まりの `std::size_t`）を渡します。パス上の順序は保持しません。両端が同じ照会では、頂点版はその1頂点、辺版は空の集合を集計します。外部の集計を空にして開始し、正常終了時には空に戻ります。コールバックから木を変更しないでください。コールバックが例外を送出した場合、集計は途中の状態になります。

次の照会へ進むたびに端点をつなぐ経路に沿って集計を更新します。頂点版では最近共通祖先が変わるときにその分も調整します。

`block_size` に正の幅を指定できます。0 なら自動で選びます。幅 $b$、照会数 $q$ に対し、追加・削除は $O(qb+n(n/b+1)+q)$ 回です。このほかに準備と整列で $O(n+q\log(q+1))$ 時間かかります。作業領域は $O(n+q)$ です。

## 入力と例外

頂点数が負の場合や、頂点数や内部配列の長さが上限を超える場合は `std::length_error` を送出します。通常版は次の入力も検査します。`SKIP_RUNTIME_CHECKS` を定義するときは呼び出し側で条件を満たしてください。

- 根、辺の端点、照会の頂点番号が範囲外なら `std::out_of_range`。
- 閉路、多重辺、非連結な入力、負の `block_size` は `std::invalid_argument`。

## 使用例

```cpp
const std::array edges{std::pair{0, 1}, std::pair{1, 2}};
const std::array queries{std::pair{0, 2}, std::pair{2, 2}};
sirkit::TreeMo tree(3, edges);
int active = 0;
std::array<int, 2> answer{};
tree.run(queries, [&](int) { ++active; }, [&](int) { --active; },
         [&](std::size_t i) { answer[i] = active; }); // {3, 1}
```

[使用例](../Examples/tree_mo_example.cpp)・[AtCoder Verify](../Verify/current/submissions/tree_mo.cpp)

[アルゴリズム解説](algorithms/tree_mo.md)
