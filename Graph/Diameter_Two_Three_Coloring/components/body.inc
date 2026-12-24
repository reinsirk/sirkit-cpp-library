#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#ifndef SIRKIT_DIAMETER_TWO_THREE_COLORING_DEFINED
#define SIRKIT_DIAMETER_TWO_THREE_COLORING_DEFINED

namespace reinsirk::detail
{
struct DiameterTwoThreeColoring
{
    using Masks = std::vector<int>;
    using Sample = std::vector<std::pair<int, int>>;
    using Votes = std::vector<std::array<int, 3>>;
    using Answer = std::optional<std::vector<int>>;

    int n;
    std::span<const std::pair<int, int>> edges;
    int width; // bit_width(n)。VC次元の上界。
    std::vector<std::size_t> offset;
    std::vector<int> adjacent;
    bool loop = false;

    DiameterTwoThreeColoring(int vertices, std::span<const std::pair<int, int>> input)
        : n(vertices), edges(input), width(std::bit_width(static_cast<unsigned>(n))),
          offset(n + 1), adjacent(2 * edges.size())
    {
        for (const auto &[u, v] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (u < 0 || v < 0 || u >= n || v >= n)
                throw std::out_of_range("three_coloring_diameter_two: invalid vertex");
#endif
            loop |= u == v;
            ++offset[u];
            ++offset[v];
        }
        for (int u = 0; u < n; ++u) offset[u + 1] += offset[u];
        for (const auto &[u, v] : edges)
        {
            adjacent[--offset[u]] = v;
            adjacent[--offset[v]] = u;
        }
    }

    std::span<const int> neighbors(int v) const
    {
        return std::span<const int>(adjacent).subspan(offset[v], offset[v + 1] - offset[v]);
    }

    // 確定した色を近傍から除く。各頂点は高々1回キューに入る。
    bool propagate(Masks &mask) const
    {
        std::vector<int> queue;
        for (int v = 0; v < n; ++v)
        {
            if (mask[v] == 0) return false;
            if (std::has_single_bit(static_cast<unsigned>(mask[v]))) queue.push_back(v);
        }
        return spread(mask, queue);
    }

    bool spread(Masks &mask, std::vector<int> &queue) const
    {
        for (std::size_t i = 0; i < queue.size(); ++i)
        {
            const int u = queue[i];
            for (int v : neighbors(u))
            {
                if ((mask[v] & mask[u]) == 0) continue;
                mask[v] ^= mask[u];
                if (mask[v] == 0) return false;
                if (std::has_single_bit(static_cast<unsigned>(mask[v]))) queue.push_back(v);
            }
        }
        return true;
    }

    // 全頂点で最小の色を試す。衝突したら、2色残った頂点の候補が共通かを調べる。
    Answer finish(const Masks &mask) const
    {
        auto answer = mask;
        const auto conflict = [&](const auto &edge)
        {
            const auto [u, v] = edge;
            return (mask[u] & -mask[u]) == (mask[v] & -mask[v]);
        };
        if (std::ranges::any_of(edges, conflict))
        {
            int pair = 0;
            for (int bits : mask)
            {
                if (std::has_single_bit(static_cast<unsigned>(bits))) continue;
                if (pair != 0 && pair != bits) return finish_sat(mask);
                pair = bits;
            }
            std::vector<int> queue;
            for (int v = 0; v < n; ++v)
            {
                if (answer[v] != pair) continue;
                answer[v] = pair & -pair; // 連結成分ごとに一方を選べば残りが決まる。
                queue.assign(1, v);
                if (!spread(answer, queue)) return std::nullopt;
            }
        }
        for (int &bits : answer) bits = std::countr_zero(static_cast<unsigned>(bits));
        return answer;
    }

    // 伝播後、各頂点に残った1色か2色を小さい順にfalseとtrueに割り当てる。
    // 単色の頂点では両方の真偽値が同じ色を表す。隣接頂点との共通色は既にない。
    Answer finish_sat(const Masks &mask) const
    {
        TwoSat sat(n);
        for (const auto &[u, v] : edges)
        {
            for (int common = mask[u] & mask[v]; common; common &= common - 1)
            {
                const int bit = common & -common;
                sat.add_clause(u, bit == (mask[u] & -mask[u]), v, bit == (mask[v] & -mask[v]));
            }
        }
        if (!sat.satisfiable()) return std::nullopt;
        std::vector<int> answer(n);
        for (int v = 0; v < n; ++v)
        {
            const auto colors = static_cast<unsigned>(mask[v]);
            answer[v] = sat.value(v) ? std::bit_width(colors) - 1 : std::countr_zero(colors);
        }
        return answer;
    }

    // 単色伝播を通る部分彩色が頂点。一座標だけ色の違う3通りが揃えば超辺。
    // 各層で次数6*width以下を同時に除く。必要な周辺の生存判定だけ再計算する。
    bool alive(const Masks &base, Sample &labels, int layer) const
    {
        if (layer == 0)
        {
            auto mask = base;
            for (const auto &[v, bit] : labels) mask[v] = bit;
            return propagate(mask);
        }
        if (labels.size() <= static_cast<std::size_t>(6 * width)) return false;
        if (!alive(base, labels, layer - 1)) return false;
        int degree = 0;
        for (auto &[v, bit] : labels)
        {
            const int saved = bit;
            const int others = 7 ^ saved;
            bit = others & -others;
            bool complete = alive(base, labels, layer - 1);
            bit ^= others;
            complete = complete && alive(base, labels, layer - 1);
            bit = saved;
            if (complete && ++degree > 6 * width) return true;
        }
        return false;
    }

    // 最後の座標で、最初に脱落する色を除外候補とする。同時なら小さい色。
    int predict(const Masks &base, Sample &labels) const
    {
        for (int layer = 0;; ++layer)
        {
            for (int c = 0; c < 3; ++c)
            {
                labels.back().second = 1 << c;
                if (!alive(base, labels, layer)) return c;
            }
        }
    }

    // 3色とも残る頂点から高々36*width個を標本に取る。正しい色を推測できた標本を
    // 含むよう、重複を除いたすべての標本とその色を列挙する。
    Answer cover(const Masks &base, const Votes &votes) const
    {
        const auto limit = std::min<std::size_t>(36 * width, std::ranges::count(base, 7));
        Sample labels;
        const auto extend = [&](auto &self, int start) -> Answer
        {
            for (int u = start; u < n; ++u)
            {
                if (base[u] != 7) continue;
                for (int bit = 1; bit <= 4; bit <<= 1)
                {
                    labels.emplace_back(u, bit);
                    auto mask = base;
                    for (const auto &[v, color] : labels) mask[v] = color;
                    if (propagate(mask))
                    {
                        auto next = votes;
                        bool unresolved = false; // 1色を除いても2色残るので再伝播は不要。
                        for (int v = 0; v < n; ++v)
                        {
                            if (mask[v] != 7) continue;
                            labels.emplace_back(v, 0);
                            const int c = predict(base, labels);
                            labels.pop_back();
                            if (++next[v][c] == 4 * width) mask[v] ^= 1 << c;
                            else unresolved = true;
                        }
                        if (auto answer = unresolved ? cover(mask, next) : finish(mask)) return answer;
                        if (labels.size() < limit)
                        {
                            if (auto answer = self(self, u + 1)) return answer;
                        }
                    }
                    labels.pop_back();
                }
            }
            return std::nullopt;
        };
        return extend(extend, 0);
    }

    // 直径を使うのはリスト被覆の段階だけ。通常の分岐で済む入力で全点探索しない。
    void check_diameter() const
    {
        std::vector<int> seen(n, -1), scanned(n, -1);
        for (int u = 0; u < n; ++u)
        {
            seen[u] = u;
            for (int v : neighbors(u))
            {
                if (scanned[v] == u) continue;
                scanned[v] = u;
                seen[v] = u;
                for (int w : neighbors(v)) seen[w] = u;
            }
            if (std::ranges::any_of(seen, [u](int t) { return t != u; }))
                throw std::invalid_argument("three_coloring_diameter_two: diameter exceeds two");
        }
    }

    // 2色に絞れた頂点も分岐候補。完全二部グラフなら最初の頂点と反対側を次に選ぶ。
    Answer search(const Masks &mask, int budget, bool interchangeable) const
    {
        int pivot = -1;
        if (std::ranges::find(mask, 7) == mask.end()) return finish(mask);
        std::ptrdiff_t best = 0;
        for (int v = 0; v < n; ++v)
        {
            if (std::has_single_bit(static_cast<unsigned>(mask[v]))) continue;
            const auto degree = (mask[v] == 7) + std::ranges::count_if(neighbors(v), [&](int u) { return mask[u] == 7; });
            if (degree > best)
            {
                best = degree;
                pivot = v;
            }
        }
        if (budget == 0)
        {
            check_diameter();
            return cover(mask, Votes(n));
        }
        for (int bits = interchangeable ? 1 : mask[pivot]; bits; bits &= bits - 1)
        {
            auto next = mask;
            next[pivot] = bits & -bits;
            if (propagate(next))
            {
                if (auto answer = search(next, budget - 1, false)) return answer;
            }
        }
        return std::nullopt;
    }
};
} // namespace reinsirk::detail

[[nodiscard]] inline std::optional<std::vector<int>> three_coloring_diameter_two(
    int n, std::span<const std::pair<int, int>> edges, std::span<const int> allowed = {})
{
    if (n < 0 || n > std::numeric_limits<int>::max() / 2)
        throw std::length_error("three_coloring_diameter_two: invalid vertex count");
#ifndef SKIP_RUNTIME_CHECKS
    if (!allowed.empty() && allowed.size() != static_cast<std::size_t>(n))
        throw std::invalid_argument("three_coloring_diameter_two: wrong number of masks");
    for (int mask : allowed)
    {
        if (static_cast<unsigned>(mask) > 7)
            throw std::invalid_argument("three_coloring_diameter_two: invalid mask");
    }
#endif
    const reinsirk::detail::DiameterTwoThreeColoring graph(n, edges);
    std::vector<int> mask(n, 7);
    if (!allowed.empty()) std::ranges::copy(allowed, mask.begin());
    if (graph.loop || (!allowed.empty() && !graph.propagate(mask))) return std::nullopt;
    return graph.search(mask, graph.width * graph.width, allowed.empty());
}

#endif
