// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Topological_Order_Counter.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/topological_order_counter.md
//
// API一覧
// TopologicalOrderCounter(n,edges): 0≤n≤20 の有向グラフ。各辺は (先に置く頂点,後に置く頂点)。
//   頂点は0始まり。閉路があれば順序は0通り。前計算 O(n2^n+m) 時間、O(2^n+n) 領域。
// size()/count(): 頂点数/順序の総数。O(1)。個数は uint64_t の正確値。
// order_at(k): 辞書順で0始まりの第k番目の順序。範囲外はnullopt。O(n²)。
//   候補を選ぶたびに、現在の接頭辞から始まる完成順序の中に第k候補が残る。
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
        for (const auto &[u, v] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (!is_vertex(u) || !is_vertex(v))
            {
                throw std::out_of_range("TopologicalOrderCounter: invalid endpoint");
            }
#endif
            prerequisites_[v] |= bit(u);
        }
        full_ = bit(n) - 1;
        completions_.resize(static_cast<std::size_t>(full_) + 1);
        completions_[full_] = 1;
        for (std::uint32_t mask = full_; mask != 0;)
        {
            --mask;
            std::uint64_t ways = 0;
            for (std::uint32_t left = full_ ^ mask; left != 0; left &= left - 1)
            {
                const int u = std::countr_zero(left);
                if (can_place(mask, u))
                {
                    ways += completions_[mask | bit(u)];
                }
            }
            completions_[mask] = ways;
        }
    }

    int size() const noexcept
    {
        return n_;
    }

    std::uint64_t count() const noexcept
    {
        return completions_[0];
    }

    std::optional<std::vector<int>> order_at(std::uint64_t k) const
    {
        if (k >= count())
        {
            return std::nullopt;
        }
        std::vector<int> order;
        order.reserve(n_);
        std::uint32_t mask = 0;
        while (mask != full_)
        {
            for (std::uint32_t left = full_ ^ mask;; left &= left - 1)
            {
                const int u = std::countr_zero(left);
                if (!can_place(mask, u))
                {
                    continue;
                }
                const std::uint32_t next = mask | bit(u);
                const std::uint64_t ways = completions_[next];
                if (k < ways)
                {
                    order.push_back(u);
                    mask = next;
                    break;
                }
                k -= ways;
            }
        }
        return order;
    }

    std::optional<std::uint64_t> rank(std::span<const int> order) const
    {
        if (order.size() != static_cast<std::size_t>(n_))
        {
            return std::nullopt;
        }
        std::uint32_t mask = 0;
        std::uint64_t position = 0;
        for (int u : order)
        {
            if (!is_vertex(u) || (mask & bit(u)) != 0 || !can_place(mask, u))
            {
                return std::nullopt;
            }
            const std::uint32_t before = (bit(u) - 1) & ~mask;
            for (std::uint32_t left = before; left != 0; left &= left - 1)
            {
                const int v = std::countr_zero(left);
                if (can_place(mask, v))
                {
                    position += completions_[mask | bit(v)];
                }
            }
            mask |= bit(u);
        }
        return position;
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

    bool can_place(std::uint32_t prefix, int vertex) const noexcept
    {
        return (prerequisites_[vertex] & prefix) == prerequisites_[vertex];
    }

    int n_;
    std::uint32_t full_ = 0;
    std::array<std::uint32_t, kMaximumVertices> prerequisites_{};
    std::vector<std::uint64_t> completions_;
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
    std::vector<int> parent(n, -1);
    const auto find = [&](int u) {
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
    std::vector<std::vector<int>> outgoing(n);
    std::vector<std::size_t> indegree(n);
    for (const auto &[u, v] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("count_topological_orders_mod: invalid endpoint");
        }
#endif
        outgoing[u].push_back(v);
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

    struct Component
    {
        int first = -1;
        int last = -1;
        int size = 0;
    };
    std::vector<Component> components(n);
    std::vector<int> next(n, -1), local(n), ready;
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
        for (int v : outgoing[u])
        {
            if (--indegree[v] == 0)
            {
                ready.push_back(v);
            }
        }
    }
    if (ready.size() != static_cast<std::size_t>(n))
    {
        return 0;
    }

    // n! / ∏ size! の素因数 Prime を除いてから、残った分母の逆元を取る。
    auto [numerator, exponent] = detail::topological_order_factorial<Prime>(n);
    std::uint64_t denominator = 1;
    for (const auto &component : components)
    {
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
        // 隣り合う頂点をすべて辺で結べば、その順序しかない。
        int u = component.first;
        while (u >= 0 && next[u] >= 0)
        {
            const auto &neighbors = outgoing[u];
            if (std::find(neighbors.begin(), neighbors.end(), next[u]) == neighbors.end())
            {
                break;
            }
            u = next[u];
        }
        if (u == component.last)
        {
            continue;
        }
        local_edges.clear();
        for (int v = component.first; v >= 0; v = next[v])
        {
            for (int w : outgoing[v])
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
