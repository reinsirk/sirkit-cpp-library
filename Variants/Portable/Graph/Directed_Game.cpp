// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Directed_Game.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/directed_game.md
//
// API一覧
// solve_directed_game(n,edges): 2人が有向辺を交互にたどり、動けない側が負けるゲームを解く。
//   edgesは0始まりの(from,to)。同じ頂点や辺を再訪可。時間・領域O(n+m)。
//   各頂点のDirectedGamePosition{outcome,plies,next}を返す。
//   outcomeは手番側のwin/lose/draw。無限に続けて互いに負けを避けられるならdraw。
//   pliesは勝者が早く終わらせ、敗者が粘る場合の残り手数。drawなら-1。
//   nextはその手数を達成できる移動先。drawでは引き分けを保つ行先。終端は-1。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DIRECTED_GAME_DEFINED
#define SIRKIT_DIRECTED_GAME_DEFINED

enum class DirectedGameOutcome : std::uint8_t
{
    win,
    lose,
    draw,
};

struct DirectedGamePosition
{
    DirectedGameOutcome outcome = DirectedGameOutcome::draw;
    int plies = -1;
    int next = -1;
};

inline std::vector<DirectedGamePosition> solve_directed_game(
    int n, std::span<const std::pair<int, int>> edges)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n < 0)
    {
        throw std::invalid_argument("directed game: negative vertex count");
    }
#endif
    using Outcome = DirectedGameOutcome;
    if (edges.empty())
    {
        return std::vector<DirectedGamePosition>(n, {Outcome::lose, 0, -1});
    }

    // 入辺が2本までなら始点を直接保存し、3本目からは {kList, リスト番号} に切り替える。
    constexpr int kEmpty = -1;
    constexpr int kList = -2;
    std::vector<DirectedGamePosition> result(n);
    std::vector<std::size_t> remaining(n);
    std::vector<std::array<int, 2>> rows(n, {kEmpty, kEmpty});
    std::vector<std::vector<int>> lists;
    lists.reserve(std::min<std::size_t>(n, edges.size() / 3));
    for (const auto &[u, v] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("directed game: endpoint out of range");
        }
#endif
        if (remaining[u]++ == 0)
        {
            result[u].next = v;
        }

        auto &[first, second] = rows[v];
        if (first == kList)
        {
            lists[second].push_back(u);
        }
        else if (first == kEmpty)
        {
            first = u;
        }
        else if (second == kEmpty)
        {
            second = u;
        }
        else
        {
            auto &list = lists.emplace_back();
            list.reserve(4);
            list.push_back(first);
            list.push_back(second);
            list.push_back(u);
            first = kList;
            second = static_cast<int>(lists.size() - 1);
        }
    }

    // 入辺を持つ頂点だけが他の局面に結果を伝える。
    std::vector<int> pending;
    pending.reserve(std::min<std::size_t>(n, edges.size()));
    int undecided = n;
    for (int v = 0; v < n; ++v)
    {
        if (remaining[v] == 0)
        {
            result[v] = {Outcome::lose, 0, -1};
            --undecided;
            if (rows[v][0] != kEmpty)
            {
                pending.push_back(v);
            }
        }
    }

    const auto incoming = [&](int v) -> std::span<const int>
    {
        const auto &[first, second] = rows[v];
        if (first == kList)
        {
            return lists[second];
        }
        return {rows[v].data(), second == kEmpty ? 1u : 2u};
    };
    // remaining が 0 の頂点は確定済み。負けへの最初の辺、または勝ちへの最後の辺で確定する。
    for (std::size_t i = 0; i < pending.size(); ++i)
    {
        const int v = pending[i];
        const auto position = result[v];
        const bool win = position.outcome == Outcome::win;
        for (int u : incoming(v))
        {
            auto &count = remaining[u];
            if (count == 0 || (win && --count != 0))
            {
                continue;
            }
            count = 0;
            result[u] = {win ? Outcome::lose : Outcome::win, position.plies + 1, v};
            --undecided;
            if (rows[u][0] != kEmpty)
            {
                pending.push_back(u);
            }
        }
    }

    // 終端に入る辺がなければ、最初に記録した辺で引き分けを保てる。
    // 勝敗が伝わった場合は、引き分け同士の辺を逆順にたどって入力順で最初の辺を残す。
    if (undecided != 0 && !pending.empty())
    {
        for (std::size_t i = edges.size(); i > 0; --i)
        {
            const auto [u, v] = edges[i - 1];
            if (remaining[u] != 0 && remaining[v] != 0)
            {
                result[u].next = v;
            }
        }
    }
    return result;
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
