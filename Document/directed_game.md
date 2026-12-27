# 有向グラフ上のゲームを後退解析する

2 人が交互に有向辺を 1 本ずつたどり、動けなくなった側が負けるゲームを解きます。同じ頂点や辺を何度でも使えるルールです。どの頂点から始めても、双方が最善を尽くしたときの勝敗と次の一手が分かります。

## `solve_directed_game`

```text
std::vector<DirectedGamePosition> solve_directed_game(
    int n, std::span<const std::pair<int, int>> edges);
```

頂点数 `n` と有向辺の列 `edges` を受け取り、頂点番号順に `DirectedGamePosition` を返します。組 `(u, v)` は $u$ から $v$ への辺です。自己ループも多重辺も使えます。

- `outcome` はその頂点で手番を持つ側の結果です。`DirectedGameOutcome::win` は勝ち、`lose` は負け、`draw` は引き分けを表します。
- `plies` は勝つ側が最短で決着をつけ、負ける側ができるだけ長く粘ったときの残り手数です。引き分けなら `-1` です。
- `next` はその手数を達成する移動先の頂点番号です。引き分けなら、そのまま引き分けを保てる辺のうち入力で最初の辺を選びます。動けないときは `-1` です。

`n` は 0 以上で、各端点は $0$ 以上 $n$ 未満です。`n` が 0 で辺がなければ、戻り値は空の配列です。通常版では、`n` が負なら `std::invalid_argument`、端点が範囲外なら `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義するとこの検査を省きます。

辺数を $m$ として、時間・領域ともに $O(n+m)$ です。関数は入力を変更せず、戻り値は入力への参照を持ちません。

## 使用例

```cpp
const std::array edges{std::pair{0, 1}, std::pair{2, 2}};
const auto positions = sirkit::solve_directed_game(3, edges);
using Outcome = sirkit::DirectedGameOutcome;
assert(positions[0].outcome == Outcome::win && positions[0].next == 1);
assert(positions[1].outcome == Outcome::lose && positions[1].plies == 0);
assert(positions[2].outcome == Outcome::draw && positions[2].next == 2);
```

[本体](../Graph/Directed_Game.cpp)・[使用例](../Examples/directed_game_example.cpp)・[Verify](../Verify/current/submissions/directed_game.cpp)

[アルゴリズム解説](algorithms/directed_game.md)
