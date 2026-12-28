// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Simple_Cycle_Counts.cpp
// 参考（最大の頂点を固定する部分集合DP）: https://atcoder.jp/contests/abc411/editorial/13360
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/simple_cycle_counts.md
//
// API一覧
// simple_cycle_counts_by_length(n,edges,mod=998244353): 長さiの単純閉路数をmodで割った余りを添字iに格納した長さn+1のint列。
// 0<=n<=20、mod>0。頂点は0始まり。無向辺を入力順に区別し、自己ループは無視する。
// 始点と向きは区別しない。平行な2辺も1閉路。添字0と1は存在すれば0。
// mを辺数としてO(m+n^2 2^n+1)時間、O(n 2^n+1)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SIMPLE_CYCLE_COUNTS_DEFINED
#define SIRKIT_SIMPLE_CYCLE_COUNTS_DEFINED

namespace detail
{
struct SimpleCycleCounter
{
    using Word = std::uint32_t;
    using Wide = std::uint64_t;
    static constexpr int kMax = 20;
    using Row = std::array<Word, kMax>;
    using Matrix = std::array<Row, kMax>;
    using Counts = std::array<Word, kMax + 1>;

    Word twice;
    Matrix weight{};
    Row neighbors{};
    Counts closed{};

    static constexpr Word bit(int i)
    {
        return Word{1} << i;
    }

    SimpleCycleCounter(int n, std::span<const std::pair<int, int>> edges, int mod)
        : twice(Word{2} * static_cast<Word>(mod))
    {
        if (n < 0 || n > kMax)
        {
            throw std::length_error("simple_cycle_counts_by_length: vertex count must be in [0,20]");
        }
        if (mod <= 0)
        {
            throw std::invalid_argument("simple_cycle_counts_by_length: nonpositive modulus");
        }
        // 同じ辺が続く入力でもカウンターへの書き込みを2本に分ける。
        using Frequencies = std::array<std::array<std::size_t, kMax>, kMax>;
        std::array<Frequencies, 2> count{};
        unsigned lane = 0;
        for (const auto &[u, v] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (u < 0 || u >= n || v < 0 || v >= n)
            {
                throw std::out_of_range("simple_cycle_counts_by_length: invalid endpoint");
            }
#endif
            ++count[lane++ & 1][u][v];
        }
        for (int u = 0; u < n; ++u)
        {
            for (int v = 0; v < u; ++v)
            {
                const Word c = static_cast<Word>((count[0][v][u] + count[0][u][v] + count[1][v][u] + count[1][u][v]) % twice);
                // 長さ2の閉路には異なる2辺が必要。向き付きでは c(c-1) 通り。
                closed[2] = static_cast<Word>((closed[2] + Wide{c} * (c - 1)) % twice);
                if (c != 0 && c != static_cast<Word>(mod))
                {
                    weight[u][v] = weight[v][u] = c;
                    neighbors[u] |= bit(v);
                    neighbors[v] |= bit(u);
                }
            }
        }
        blocks(bit(n) - 1);
    }

    // 関節点の両側にはまたがれない。残りの連結成分ごとに関節点を残して分ける。
    void blocks(Word vertices)
    {
        while (std::popcount(vertices) >= 3)
        {
            bool split = false;
            for (auto cut = vertices; cut; cut &= cut - 1)
            {
                const int u = std::countr_zero(cut);
                const auto rest = vertices ^ bit(u);
                if (std::popcount(neighbors[u] & rest) < 2)
                {
                    vertices = rest;
                    split = true;
                    break;
                }
                Word seen = 0, queue = rest & (0U - rest);
                while (queue)
                {
                    const int v = std::countr_zero(queue);
                    seen |= bit(v);
                    queue = (queue | neighbors[v]) & rest & ~seen;
                }
                if (seen != rest)
                {
                    blocks(seen | bit(u));
                    vertices ^= seen;
                    split = true;
                    break;
                }
            }
            if (!split)
            {
                solve(vertices);
                return;
            }
        }
    }

    bool equivalent(int u, int v, Word vertices) const
    {
        for (auto left = vertices & ~(bit(u) | bit(v)); left; left &= left - 1)
        {
            const int w = std::countr_zero(left);
            if (weight[u][w] != weight[v][w])
            {
                return false;
            }
        }
        return true;
    }

    struct Block
    {
        Matrix w{};
        Row adj{}, choices{}, stride{};
        std::array<int, kMax> begin{}, end{};
        Word twins = 0, states = 0;

        // 同じ組では先頭から使っていく。mask の各組の末尾だけが終点候補になる。
        template <bool dense, bool large>
        void paths(Row *dp, int start, Word twice, Counts &closed) const
        {
            const auto all = bit(start) - 1;
            const Word rows = stride[start - 1];
            Word cursor = 0;
            std::vector<Word> live;
            if constexpr (!dense)
            {
                live.resize(states);
                for (auto next = adj[start] & all & ~(twins << 1); next; next &= next - 1)
                {
                    const int u = std::countr_zero(next);
                    live[stride[u]] = bit(u);
                }
            }
            Word mask = 0;
            for (Word i = 1; i < states; ++i)
            {
                if (++cursor == rows)
                {
                    cursor = 0;
                }
                // 混合基数の次の状態。最初の空き位置を埋めて下位の組を0個に戻す。
                if (twins)
                {
                    const int add = std::countr_one(mask);
                    mask = (mask | bit(add)) & ~(bit(begin[add]) - 1);
                }
                else
                {
                    mask = i;
                }
                Word ends;
                if constexpr (dense)
                {
                    ends = mask ^ ((mask >> 1) & twins);
                }
                else
                {
                    ends = live[i];
                    if (!ends)
                    {
                        continue;
                    }
                }
                Wide sum = 0;
                Word links = 0;
                Row current{};
                for (; ends; ends &= ends - 1)
                {
                    const int u = std::countr_zero(ends);
                    const auto prior = i - stride[u];
                    Wide ways = w[start][u];
                    if (prior)
                    {
                        ways = 0;
                        const Word slot = (cursor < stride[u] ? cursor + rows : cursor) - stride[u];
                        const auto *previous = dp[slot].data();
                        if constexpr (dense)
                        {
                            for (int v = 0; v < kMax; ++v)
                            {
                                ways += Wide{previous[v]} * w[u][v];
                            }
                        }
                        else
                        {
                            for (auto from = live[prior] & adj[u]; from; from &= from - 1)
                            {
                                const int v = std::countr_zero(from);
                                ways += Wide{previous[v]} * w[u][v];
                                if constexpr (large)
                                {
                                    ways %= twice;
                                }
                            }
                        }
                    }
                    const auto value = static_cast<Word>(ways * choices[u] % twice);
                    current[u] = value;
                    if constexpr (!dense)
                    {
                        if (value)
                        {
                            links |= adj[u];
                        }
                    }
                    sum += Wide{value} * w[start][u];
                    if constexpr (large)
                    {
                        sum %= twice;
                    }
                }
                // 最古の参照先は i-rows なので、全て読み終えてから上書きする。
                dp[cursor] = current;
                if constexpr (!dense)
                {
                    if (adj[start] & all & ~mask)
                    {
                        for (auto next = (links & all & ~mask) & ~((twins & ~mask) << 1); next; next &= next - 1)
                        {
                            const int v = std::countr_zero(next);
                            live[i + stride[v]] |= bit(v);
                        }
                    }
                }
                const int length = std::popcount(mask) + 1;
                if (length >= 3)
                {
                    closed[length] = static_cast<Word>((closed[length] + sum) % twice);
                }
            }
        }

        // 各組の使用個数を1桁にまとめる。stride[i]は頂点iを加えたときの増分。
        void count(int n, Word largest, Word common, Word twice, Counts &closed)
        {
            std::unique_ptr<Row[]> dp;
            for (int start = n - 1; start >= 2; --start)
            {
                const Word all = bit(start) - 1;
                if (std::popcount(adj[start] & all) < 2)
                {
                    continue;
                }
                int arcs = 0;
                states = 1;
                for (int i = 0; i < start; ++i)
                {
                    arcs += std::popcount(adj[i] & all);
                    choices[i] = std::min(end[i], start) - i;
                    stride[i] = states;
                    if (choices[i] == 1)
                    {
                        states *= i + 2 - begin[i];
                    }
                }
                if (!dp)
                {
                    dp = std::make_unique_for_overwrite<Row[]>(stride[start - 1]);
                }
                // 20ビット以下の重みなら、20項の和をさらに20倍しても64ビットに収まる。
                if (largest >= bit(20))
                {
                    paths<false, true>(dp.get(), start, twice, closed);
                }
                else if (arcs * 2 > start * start && common == 1)
                {
                    paths<true, false>(dp.get(), start, twice, closed);
                }
                else
                {
                    paths<false, false>(dp.get(), start, twice, closed);
                }
            }
        }
    };

    void solve(Word vertices)
    {
        int n = 0;
        Block block;
        std::array<int, kMax> order{};
        for (auto rest = vertices; rest;)
        {
            const int first = n;
            const int u = std::countr_zero(rest);
            for (auto options = rest; options; options &= options - 1)
            {
                const int v = std::countr_zero(options);
                if (equivalent(u, v, vertices))
                {
                    order[n++] = v;
                    rest ^= bit(v);
                }
            }
            for (int i = first; i < n; ++i)
            {
                block.begin[i] = first;
                block.end[i] = n;
                if (i + 1 < n)
                {
                    block.twins |= bit(i);
                }
            }
        }
        Word largest = 0, common = twice / 2;
        for (int i = 0; i < n; ++i)
        {
            for (int j = 0; j < n; ++j)
            {
                if (auto value = weight[order[i]][order[j]])
                {
                    largest = std::max(largest, value);
                    if (common > 1)
                    {
                        common = std::gcd(common, value);
                    }
                    block.w[i][j] = value;
                    block.adj[i] |= bit(j);
                }
            }
        }

        block.count(n, largest, common, twice, closed);
    }
};
} // namespace detail

inline std::vector<int> simple_cycle_counts_by_length(
    int n, std::span<const std::pair<int, int>> edges, int mod = 998244353)
{
    detail::SimpleCycleCounter counter(n, edges, mod);
    std::vector<int> result(n + 1);
    for (int len = 2; len <= n; ++len)
    {
        result[len] = static_cast<int>(counter.closed[len] / 2);
    }
    return result;
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
