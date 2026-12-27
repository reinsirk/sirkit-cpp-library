// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Topological_Order_Counter.cpp
// 参考（先後関係を満たす順序の数え上げ）: https://atcoder.jp/contests/abc041/tasks/abc041_d
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/topological_order_counter.md
//
// API一覧
// TopologicalOrderCounter(n,edges): 0≤n≤20 の有向グラフ。各辺は (先に置く頂点,後に置く頂点)。
//   頂点は0始まり。閉路があれば順序は0通り。前計算 O(n2^n+m+1) 時間、O(2^n+n) 領域。
// mは辺数。Sは各鎖の(頂点数+1)の積、Dは到達する状態数。O(n²+m+S+nD+1)時間・O(n+S)領域。
// サイズ0の順序は1通り。コピーは独立し、移動元は頂点数0に戻る。
// size()/count(): 頂点数/順序の総数。O(1)。個数は uint64_t の正確値。
// order_at(k): 辞書順で0始まりの第k番目の順序。範囲外はnullopt。O(n²)。
// prefix_range(prefix): prefixで始まる順序の辞書順順位を半開区間で返す。該当しなければnullopt。O(n²+1)。
// rank(order): 指定順序の辞書順順位。トポロジカル順序でなければnullopt。O(n²)。
// count_topological_orders_mod<Prime=998244353>(n,edges): 順序数を任意の32ビット素数で割った余り。
// 弱連結成分ごとに数える。順序が一意でない成分は頂点数20以下（成分の混ぜ方が法の倍数なら0）。
// 閉路は0、空グラフは1。sは一意でない各成分の頂点数。O((n+m)α(n+1)+Σs2^s)時間。
// 領域はO(n+m+max 2^s)。n>=Primeでも使える。多重辺は同じ先後制約として扱う。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TOPOLOGICAL_ORDER_COUNTER_DEFINED
#define SIRKIT_TOPOLOGICAL_ORDER_COUNTER_DEFINED

class TopologicalOrderCounter
{
public:
    explicit TopologicalOrderCounter(int n, std::span<const std::pair<int, int>> edges)
        : n_(n)
    {
        if (n < 0 || n > kMaximumVertices)
        {
            throw std::length_error("TopologicalOrderCounter: vertex count must be between 0 and 20");
        }
        std::array<std::uint32_t, kMaximumVertices> prerequisites{};
        for (const auto &[u, v] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (!is_vertex(u) || !is_vertex(v))
            {
                throw std::out_of_range("TopologicalOrderCounter: invalid endpoint");
            }
#endif
            prerequisites[v] |= bit(u);
        }
        full_ = bit(n) - 1;
        // 冗長な辺を含んでも、同じ制約を持つ頂点をまとめられるよう推移閉包を取る。
        for (int k = 0; k < n; ++k)
        {
            for (int v = 0; v < n; ++v)
            {
                if (prerequisites[v] & bit(k))
                {
                    prerequisites[v] |= prerequisites[k];
                }
            }
        }
        std::array<std::uint32_t, kMaximumVertices> successors{};
        for (int v = 0; v < n; ++v)
        {
            if (prerequisites[v] & bit(v))
            {
                completions_.emplace_back();
                return;
            }
            for (auto p = prerequisites[v]; p; p &= p - 1)
            {
                successors[std::countr_zero(p)] |= bit(v);
            }
        }

        // 先行・後続の両方が等しい頂点は、個数を求めるときだけ番号順に選ぶ。
        auto canonical = prerequisites;
        std::array<std::uint32_t, kMaximumVertices> choices{}, chains{}, equivalent{};
        int chain_count = 0;
        for (auto rest = full_; rest;)
        {
            int u = std::countr_zero(rest);
            std::uint32_t twins = bit(u);
            for (auto left = rest & (rest - 1); left; left &= left - 1)
            {
                int v = std::countr_zero(left);
                if (prerequisites[u] == prerequisites[v] && successors[u] == successors[v])
                {
                    twins |= bit(v);
                }
            }
            for (auto left = twins; left; left &= left - 1)
            {
                int v = std::countr_zero(left);
                canonical[v] |= twins ^ left;
                equivalent[v] = twins;
                choices[v] = std::popcount(left);
            }
            // 各鎖では選んだ頂点が先頭に並ぶ。同じ組の全頂点は同じ鎖へ入れる。
            auto comparable = prerequisites[u] | successors[u];
            int c = 0;
            while (c < chain_count && (chains[c] & ~comparable) != 0)
            {
                ++c;
            }
            if (c == chain_count)
            {
                ++chain_count;
            }
            chains[c] |= twins;
            rest ^= twins;
        }
        // 鎖ごとの選択数を混合基数の1桁とする。長さ k の鎖には k+1 通りある。
        std::uint32_t states = 1;
        for (int c = 0; c < chain_count; ++c)
        {
            for (auto left = chains[c]; left; left &= left - 1)
            {
                stride_[std::countr_zero(left)] = states;
            }
            states *= 1 + std::popcount(chains[c]);
        }
        completions_.resize(states);
        completions_.back().ways = 1;
        // DAG の有効な接頭辞は必ず完成できるので、0を未計算の印にできる。
        const auto solve = [&](auto &&self, std::uint32_t mask, std::uint32_t index) -> std::uint64_t
        {
            auto &state = completions_[index];
            auto &ways = state.ways;
            if (ways != 0)
            {
                return ways;
            }
            for (auto rest = full_ ^ mask; rest; rest &= rest - 1)
            {
                const int v = std::countr_zero(rest);
                if ((canonical[v] & ~mask) == 0)
                {
                    state.ready |= equivalent[v];
                    ways += choices[v] * self(self, mask | bit(v), index + stride_[v]);
                }
            }
            return ways;
        };
        solve(solve, 0, 0);
    }

    TopologicalOrderCounter(const TopologicalOrderCounter &) = default;
    TopologicalOrderCounter(TopologicalOrderCounter &&other) noexcept
        : n_(std::exchange(other.n_, 0)), full_(std::exchange(other.full_, 0)),
          stride_(other.stride_), completions_(std::move(other.completions_))
    {
    }

    TopologicalOrderCounter &operator=(TopologicalOrderCounter other) noexcept
    {
        n_ = other.n_;
        full_ = other.full_;
        stride_ = other.stride_;
        completions_.swap(other.completions_);
        return *this;
    }

    int size() const noexcept
    {
        return n_;
    }

    std::uint64_t count() const noexcept
    {
        return n_ == 0 ? 1 : completions_[0].ways;
    }

    std::optional<std::vector<int>> order_at(std::uint64_t k) const
    {
        if (k >= count())
        {
            return std::nullopt;
        }
        std::vector<int> order(n_);
        if (count() == 1)
        {
            // 順序が一意なら全頂点が 1 本の鎖をなし、各段で候補は 1 個。
            for (int i = 0; i < n_; ++i)
            {
                order[i] = std::countr_zero(completions_[i].ready);
            }
            return order;
        }
        std::uint32_t mask = 0, index = 0;
        for (int &v : order)
        {
            auto left = completions_[index].ready & ~mask;
            // 候補を番号順に2個ずつ比較する。残り1個なら、そこに順位 k が必ず入る。
            const auto *base = completions_.data() + index;
            int u;
            for (;;)
            {
                u = std::countr_zero(left);
                left &= left - 1;
                if (!left)
                {
                    break;
                }
                auto w = base[stride_[u]].ways;
                if (k < w)
                {
                    break;
                }
                k -= w;
                u = std::countr_zero(left);
                w = base[stride_[u]].ways;
                if (k < w)
                {
                    break;
                }
                k -= w;
                left &= left - 1;
            }
            index += stride_[u];
            mask |= bit(u);
            v = u;
        }
        return order;
    }

    std::optional<std::pair<std::uint64_t, std::uint64_t>> prefix_range(std::span<const int> prefix) const
    {
        if (prefix.size() > static_cast<std::size_t>(n_) || count() == 0)
        {
            return std::nullopt;
        }
        std::uint32_t mask = 0, index = 0;
        std::uint64_t position = 0;
        for (int u : prefix)
        {
            const auto ready = completions_[index].ready & ~mask;
            if (!is_vertex(u) || !(ready & bit(u)))
            {
                return std::nullopt;
            }
            for (auto left = (bit(u) - 1) & ready; left; left &= left - 1)
            {
                position += completions_[index + stride_[std::countr_zero(left)]].ways;
            }
            mask |= bit(u);
            index += stride_[u];
        }
        return std::pair{position, position + (n_ == 0 ? 1 : completions_[index].ways)};
    }

    std::optional<std::uint64_t> rank(std::span<const int> order) const
    {
        if (order.size() != static_cast<std::size_t>(n_))
        {
            return std::nullopt;
        }
        auto r = prefix_range(order);
        if (!r)
        {
            return std::nullopt;
        }
        return r->first;
    }

private:
    static constexpr int kMaximumVertices = 20;

    static constexpr std::uint32_t bit(int vertex) noexcept
    {
        return std::uint32_t{1} << vertex;
    }

    bool is_vertex(int vertex) const noexcept
    {
        return 0 <= vertex && vertex < n_;
    }

    struct State
    {
        std::uint64_t ways = 0;
        // 同じ制約の全頂点を含める。照会では実際に使った頂点だけを除く。
        std::uint32_t ready = 0;
    };

    int n_;
    std::uint32_t full_ = 0;
    std::array<std::uint32_t, kMaximumVertices> stride_{};
    std::vector<State> completions_;
};

namespace detail
{
constexpr bool topological_order_prime(std::uint32_t value) noexcept
{
    if (value < 2)
    {
        return false;
    }
    for (std::uint32_t d = 2; d <= value / d; ++d)
    {
        if (value % d == 0)
        {
            return false;
        }
    }
    return true;
}

template <std::uint32_t Prime>
std::pair<std::uint32_t, std::uint64_t> topological_order_factorial(int n)
{
    std::uint32_t unit = 1;
    std::uint64_t exponent = 0;
    for (std::uint32_t i = 2; i <= static_cast<std::uint32_t>(n); ++i)
    {
        std::uint32_t factor = i;
        while (factor % Prime == 0)
        {
            factor /= Prime;
            ++exponent;
        }
        unit = std::uint64_t{unit} * factor % Prime;
    }
    return {unit, exponent};
}

template <std::uint32_t Prime>
std::uint32_t topological_order_inverse(std::uint32_t value)
{
    std::uint64_t power = value;
    std::uint64_t result = 1;
    for (std::uint32_t exponent = Prime - 2; exponent != 0; exponent >>= 1)
    {
        if (exponent & 1U)
        {
            result = result * power % Prime;
        }
        power = power * power % Prime;
    }
    return static_cast<std::uint32_t>(result);
}
} // namespace detail

template <std::uint32_t Prime = 998244353>
std::uint32_t count_topological_orders_mod(int n, std::span<const std::pair<int, int>> edges)
{
    static_assert(detail::topological_order_prime(Prime), "topological order modulus must be prime");
    if (n < 0)
    {
        throw std::length_error("count_topological_orders_mod: negative vertex count");
    }
    if (edges.empty())
    {
        if (static_cast<std::uint32_t>(n) >= Prime)
        {
            return 0;
        }
        return detail::topological_order_factorial<Prime>(n).first;
    }
    // 頂点数が少なく同じ制約が何度も現れるときは、後段で多重辺をたどるのを避ける。
    std::vector<std::pair<int, int>> distinct;
    if (n <= 20 && edges.size() > static_cast<std::size_t>(n * n))
    {
        std::array<std::uint32_t, 20> targets{};
        for (auto [u, v] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (u < 0 || u >= n || v < 0 || v >= n)
            {
                throw std::out_of_range("count_topological_orders_mod: invalid endpoint");
            }
#endif
            targets[u] |= std::uint32_t{1} << v;
        }
        for (int u = 0; u < n; ++u)
        {
            for (auto t = targets[u]; t; t &= t - 1)
            {
                distinct.emplace_back(u, std::countr_zero(t));
            }
        }
        edges = distinct;
    }
    std::vector<int> parent(n, -1);
    const auto find = [&](int u)
    {
        while (parent[u] >= 0)
        {
            const int p = parent[u];
            if (parent[p] >= 0)
            {
                parent[u] = parent[p];
            }
            u = p;
        }
        return u;
    };
    std::vector<std::size_t> offset(static_cast<std::size_t>(n) + 1);
    std::vector<std::size_t> indegree(n);
    for (const auto &[u, v] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("count_topological_orders_mod: invalid endpoint");
        }
#endif
        ++offset[u];
        ++indegree[v];
        int a = find(u), b = find(v);
        if (a != b)
        {
            if (parent[a] > parent[b])
            {
                std::swap(a, b);
            }
            parent[a] += parent[b];
            parent[b] = a;
        }
    }

    std::size_t end = 0;
    for (auto &x : offset)
    {
        end += x;
        x = end;
    }
    std::vector<int> targets(edges.size());
    for (auto [u, v] : edges)
    {
        targets[--offset[u]] = v;
    }
    const auto outgoing = [&](int v)
    {
        return std::span<const int>(targets).subspan(offset[v], offset[v + 1] - offset[v]);
    };

    struct Component
    {
        int first = -1;
        int last = -1;
        int size = 0;
        bool unique = true;
    };
    std::vector<Component> components(n);
    std::vector<int> next(n, -1), local(n, -1), ready;
    ready.reserve(n);
    for (int u = 0; u < n; ++u)
    {
        if (indegree[u] == 0)
        {
            ready.push_back(u);
        }
    }
    for (std::size_t head = 0; head < ready.size(); ++head)
    {
        const int u = ready[head];
        auto &component = components[find(u)];
        // 取り出し前の local は最後に入次数を減らした頂点。成分内の直前の頂点と
        // 一致しなければ、順序を入れ替えることができる。
        component.unique &= local[u] == component.last;
        if (component.last < 0)
        {
            component.first = u;
        }
        else
        {
            next[component.last] = u;
        }
        component.last = u;
        local[u] = component.size++;
        for (int v : outgoing(u))
        {
            if (--indegree[v] == 0)
            {
                local[v] = u;
                ready.push_back(v);
            }
        }
    }
    if (ready.size() != static_cast<std::size_t>(n))
    {
        return 0;
    }

    const auto &first_component = components[find(0)];
    if (first_component.size == n)
    {
        if (first_component.unique)
        {
            return 1;
        }
        return static_cast<std::uint32_t>(TopologicalOrderCounter(n, edges).count() % Prime);
    }
    // n! / ∏ size! の素因数 Prime を除いてから、残った分母の逆元を取る。
    auto [numerator, exponent] = detail::topological_order_factorial<Prime>(n);
    std::uint64_t denominator = 1;
    for (const auto &component : components)
    {
        if (component.size <= 1)
        {
            continue;
        }
        const auto [unit, power] = detail::topological_order_factorial<Prime>(component.size);
        denominator = denominator * unit % Prime;
        exponent -= power;
    }
    if (exponent != 0)
    {
        return 0;
    }
    std::uint64_t ways = std::uint64_t{numerator} *
                         detail::topological_order_inverse<Prime>(static_cast<std::uint32_t>(denominator)) % Prime;
    std::vector<std::pair<int, int>> local_edges;
    for (const auto &component : components)
    {
        if (component.unique)
        {
            continue;
        }
        local_edges.clear();
        for (int v = component.first; v >= 0; v = next[v])
        {
            for (int w : outgoing(v))
            {
                local_edges.emplace_back(local[v], local[w]);
            }
        }
        const auto count = TopologicalOrderCounter(component.size, local_edges).count();
        ways = ways * (count % Prime) % Prime;
    }
    return static_cast<std::uint32_t>(ways);
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
