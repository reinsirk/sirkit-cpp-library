#ifndef SIRKIT_TREE_DISTANCE_FREQUENCY_DEFINED
#define SIRKIT_TREE_DISTANCE_FREQUENCY_DEFINED

namespace detail
{
using TreeDistanceNtt = NTT<998244353, 3>;
using TreeDistanceSecondNtt = NTT<469762049, 3>;

inline void check_tree_distance_frequency_size(std::size_t n)
{
    if (n > TreeDistanceNtt::max_length())
    {
        throw std::length_error("tree_distance_frequency: vertex count exceeds transform capacity");
    }
}

template <std::size_t TransformLimit = TreeDistanceNtt::max_length()>
class TreeDistanceCounter
{
    static_assert(TransformLimit >= 64 && TransformLimit <= TreeDistanceNtt::max_length());
    using Count = std::int64_t;
    using Poly = std::vector<std::uint32_t>;
    using Slice = std::span<const std::uint32_t>;
    struct Bundle
    {
        int position;
        Slice depth;
    };

    TreeDistanceNtt first_;
    TreeDistanceSecondNtt second_;
    std::vector<Count> answer_, difference_;

    // 一時積は距離の範囲外にも係数を持つ。必要な範囲だけを加減する。
    void product(Slice a, Slice b, int offset, int sign)
    {
        if (std::min(a.size(), b.size()) <= 32)
        {
            for (int i = 0; i < static_cast<int>(a.size()); ++i)
            {
                const int end = std::min<int>(b.size(), static_cast<int>(answer_.size()) - offset - i);
                for (int j = std::max(0, 2 - offset - i); j < end; ++j)
                {
                    answer_[offset + i + j] += sign * Count{a[i]} * b[j];
                }
            }
            return;
        }
        if (a.size() + b.size() - 1 > TransformLimit)
        {
            if (a.size() < b.size())
            {
                std::swap(a, b);
            }
            const auto half = a.size() / 2;
            product(a.first(half), b, offset, sign);
            product(a.subspan(half), b, offset + static_cast<int>(half), sign);
            return;
        }
        const Poly x(a.begin(), a.end()), y(b.begin(), b.end());
        const auto bound = [](Slice u, Slice v)
        {
            Count sum = 0;
            for (auto z : u)
            {
                sum += z;
            }
            return sum * *std::max_element(v.begin(), v.end());
        };
        constexpr auto p = TreeDistanceNtt::modulus();
        constexpr auto q = TreeDistanceSecondNtt::modulus();
        constexpr auto inverse = ntt_power(p % q, q - 2, q);
        const auto low = first_.convolution(x, y);
        Poly high;
        if (std::min(bound(a, b), bound(b, a)) >= p)
        {
            high = second_.convolution(x, y);
        }
        const int end = std::min<int>(low.size(), static_cast<int>(answer_.size()) - offset);
        for (int i = std::max(0, 2 - offset); i < end; ++i)
        {
            Count value = low[i];
            if (!high.empty())
            {
                const auto delta = (high[i] + q - low[i] % q) % q;
                value += (Count{delta} * inverse % q) * p;
            }
            answer_[offset + i] += sign * value;
        }
    }

    // 深さ t の係数を t±位置 ごとにまとめ、各列に小さな Fenwick 木を置く。
    // 位置順に付けた列内の順位が、そのまま逆向きの項を数える境界になる。
    class Diagonals
    {
        struct Column
        {
            int begin = 0, size = 0;
            std::uint32_t sum = 0;
        };
        std::vector<Column> columns_;
        std::vector<int> rank_;
        Poly bit_;
        int origin_;

    public:
        Diagonals(const std::vector<Bundle> &groups, int direction)
        {
            int count = 0;
            int low = direction * groups.front().position, high = low;
            for (const auto &[i, a] : groups)
            {
                const int radius = static_cast<int>(a.size()) - 1;
                count += radius + 1;
                low = std::min(low, direction * i - radius);
                high = std::max(high, direction * i + radius);
            }
            origin_ = -low;
            columns_.resize(high - low + 1);
            rank_.resize(count);
            bit_.resize(count);
            for (int k = 0; k < static_cast<int>(groups.size()); ++k)
            {
                const auto &[i, a] = groups[direction > 0 ? groups.size() - 1 - k : k];
                const auto base = a.data() - groups.front().depth.data();
                for (int t = 0; t < static_cast<int>(a.size()); ++t)
                {
                    rank_[base + t] = ++columns_[origin_ + direction * i + t].size;
                }
            }
            int offset = 0;
            for (auto &c : columns_)
            {
                c.begin = offset;
                offset += c.size;
            }
        }

        void collect(int pos, Slice a, int base, Poly &band)
        {
            const int h = static_cast<int>(a.size());
            auto *column = columns_.data() + (origin_ + pos);
            // 負の指数では列の全要素が現在位置より手前にある。
            for (int t = 1 - h; t < 0; ++t)
            {
                band[t + h - 1] += column[t].sum;
            }
            for (int t = 0; t < h; ++t)
            {
                auto &c = column[t];
                const int index = rank_[base + t];
                for (int j = index - 1; j > 0; j &= j - 1)
                {
                    band[h - 1 + t] += bit_[c.begin + j - 1];
                }
                for (int j = index; j <= c.size; j += j & -j)
                {
                    bit_[c.begin + j - 1] += a[t];
                }
                c.sum += a[t];
            }
        }
    };

    // 異なる位置の横枝間。深さは横枝の根を0とするので、距離には2を加える。
    void across(std::vector<Bundle> &groups)
    {
        if (groups.size() <= 8)
        {
            for (std::size_t i = 0; i < groups.size(); ++i)
            {
                for (std::size_t j = 0; j < i; ++j)
                {
                    product(groups[i].depth, groups[j].depth, 2 + groups[j].position - groups[i].position, 1);
                }
            }
            return;
        }
        const int left = groups.back().position, right = groups.front().position;
        Poly forward, backward;
        auto add = [](Poly &out, int start, Slice a)
        {
            out.resize(std::max(out.size(), start + a.size()));
            for (std::size_t t = 0; t < a.size(); ++t)
            {
                out[start + t] += a[t];
            }
        };
        for (const auto &[i, a] : groups)
        {
            add(forward, i - left, a);
            add(backward, right - i, a);
        }
        product(forward, backward, 2 - (right - left), 1);

        // 短い横枝だけなら、逆向きの項が距離2以上に届く近傍を直接調べる。
        if (std::ranges::all_of(groups, [](const Bundle &g) { return g.depth.size() <= 16; }))
        {
            const auto longest = std::ranges::max(groups, {}, [](const Bundle &g) { return g.depth.size(); });
            const int width = static_cast<int>(longest.depth.size());
            if (width == 1)
            {
                Count self = 0;
                for (const auto &group : groups)
                {
                    self += Count{group.depth[0]} * group.depth[0];
                }
                answer_[2] -= self;
                return;
            }
            Poly local(3 * width);
            for (std::size_t k = 0; k < groups.size(); ++k)
            {
                const auto [i, a] = groups[k];
                std::fill(local.begin(), local.end(), 0);
                for (std::size_t j = k; j < groups.size(); ++j)
                {
                    const auto [p, b] = groups[j];
                    const int gap = i - p;
                    if (gap >= width + static_cast<int>(a.size()) - 1)
                    {
                        break;
                    }
                    for (int t = 0; t < static_cast<int>(b.size()); ++t)
                    {
                        local[2 * width + t - gap] += b[t];
                    }
                }
                const int begin = 2 * width + 1 - static_cast<int>(a.size());
                product(a, Slice(local).subspan(begin), 3 - static_cast<int>(a.size()), -1);
            }
            return;
        }

        const auto *first = groups.front().depth.data();
        Diagonals plus(groups, 1), minus(groups, -1);
        std::ranges::sort(groups, {}, [](const Bundle &b) { return b.depth.size(); });

        Poly band;
        for (const auto &[i, a] : groups)
        {
            const int h = static_cast<int>(a.size());
            // 逆向きの項で深さの和より位置差が大きい場合は距離2未満。
            // 積の加減は距離2以上に限る。距離1の対は経路と横枝の接続で数える。
            band.assign(2 * h - 1, 0);
            const int base = static_cast<int>(a.data() - first);
            plus.collect(i, a, base, band);
            minus.collect(-i, a, base, band);
            for (int t = 0; t < h; ++t)
            {
                band[h - 1 + t] += a[t];
            }
            product(a, band, 2 - (h - 1), -1);
        }
    }

public:
    template <class Adjacency>
    std::vector<Count> run(const Adjacency &graph)
    {
        const int n = static_cast<int>(graph.size());
        answer_.resize(n);
        if (!n)
        {
            return {};
        }
        std::vector<int> child(n + 1);
        child[0] = 1;
        bool chain = true;
#ifndef SKIP_RUNTIME_CHECKS
        std::vector<int> parent(n, -1), order{0};
        order.reserve(n);
        parent[0] = 0;
        for (std::size_t k = 0; k < order.size(); ++k)
        {
            const int v = order[k];
            chain &= graph[v].size() <= 2;
            int back = 0;
            for (int u : graph[v])
            {
                if (v && u == parent[v])
                {
                    ++back;
                    continue;
                }
                if (u < 0 || u >= n || parent[u] != -1)
                {
                    throw std::invalid_argument("tree_distance_frequency: invalid tree edge");
                }
                parent[u] = v;
                order.push_back(u);
            }
            if (v && back != 1)
            {
                throw std::invalid_argument("tree_distance_frequency: asymmetric edge");
            }
            child[k + 1] = static_cast<int>(order.size());
        }
        if (order.size() != graph.size())
        {
            throw std::invalid_argument("tree_distance_frequency: disconnected tree");
        }
#else
        for (int v = 0; v < n; ++v)
        {
            if (graph[v].size() > 2)
            {
                chain = false;
                break;
            }
        }
        if (!chain)
        {
            // 親辺では末尾を進めず、次の子で上書きする。最後の親辺用に1枠余分に取る。
            std::vector<std::pair<int, int>> queue(n + 1);
            int end = 1;
            for (int k = 0; k < n; ++k)
            {
                const auto [v, p] = queue[k];
                for (int u : graph[v])
                {
                    queue[end] = {u, v};
                    end += u != p;
                }
                child[k + 1] = end;
            }
        }
#endif
        if (chain)
        {
            for (int i = 1; i < n; ++i)
            {
                answer_[i] = n - i;
            }
            return std::move(answer_);
        }
        // 幅優先順で番号を振り直すと、子は [child[v], child[v+1]) に並ぶ。
        std::vector<int> height(n, 1), next(n, -1), start(n, -1);
        std::vector<int> forks;
        forks.reserve(n / 2);
        Count budget = 32LL * n;
        for (int v = n - 1; v >= 0; --v)
        {
            if (child[v] == child[v + 1])
            {
                continue;
            }
            if (child[v] + 1 < child[v + 1])
            {
                forks.push_back(v);
            }
            int total = 0;
            for (int u = child[v]; u < child[v + 1]; ++u)
            {
                total += height[u];
                if (height[v] <= height[u])
                {
                    height[v] = height[u] + 1;
                    next[v] = u;
                }
            }
            start[next[v]] = v;
            const int width = height[v] - 1;
            budget -= Count{width} * (total - width);
        }
        Poly pool(n, 1);
        if (budget >= 0)
        {
            // 深さ d 以上の各頂点は、距離 d の祖先をちょうど1つ持つ。
            for (int v = 1, depth = 1; v < n; v = child[v], ++depth)
            {
                answer_[depth] = n - v;
            }
            int used = 0;
            for (int u = 0; u < n; ++u)
            {
                if (start[u] >= 0)
                {
                    start[u] = start[start[u]] + 1;
                }
                else
                {
                    start[u] = used;
                    used += height[u];
                }
            }
            for (int v : forks)
            {
                if (height[v] == 2)
                {
                    const int leaves = child[v + 1] - child[v];
                    answer_[2] += Count{leaves} * (leaves - 1) / 2;
                    pool[start[v] + 1] = leaves;
                    continue;
                }
                auto *prefix = pool.data() + start[v] + 1;
                for (int u = child[v]; u < child[v + 1]; ++u)
                {
                    if (u == next[v])
                    {
                        continue;
                    }
                    const auto *a = pool.data() + start[u];
                    for (int i = 0; i < height[u]; ++i)
                    {
                        for (int j = 0; j < height[v] - 1; ++j)
                        {
                            answer_[i + j + 2] += Count{a[i]} * prefix[j];
                        }
                    }
                    for (int i = 0; i < height[u]; ++i)
                    {
                        prefix[i] += a[i];
                    }
                }
            }
            return std::move(answer_);
        }

        difference_.resize(n + 1);
        Poly storage;
        std::vector<int> branches, path;
        std::vector<Bundle> groups;
        int used = 0;
        for (int k = n - 1; k >= 0; --k)
        {
            const int head = k;
            if (start[head] >= 0)
            {
                continue;
            }
            const int length = height[head];
            start[head] = used;
            used += length;
            if (length == 1)
            {
                continue;
            }
            path.clear();
            int space = 0;
            Count work = 0;
            for (int v = head; v >= 0; v = next[v])
            {
                if (child[v] + 1 >= child[v + 1])
                {
                    continue;
                }
                path.push_back(v);
                int width = 0;
                for (int u = child[v]; u < child[v + 1]; ++u)
                {
                    if (u != next[v])
                    {
                        width = std::max(width, height[u]);
                    }
                }
                space += width;
                work += Count{width} * (height[v] - 1);
            }
            const bool direct = work <= 64LL * (length + space);
            groups.clear();
            storage.clear();
            // この経路を処理する間は各 Bundle の span を無効化しない。
            storage.reserve(space);
            for (auto it = path.rbegin(); it != path.rend(); ++it)
            {
                const int v = *it, i = length - height[v], base = start[head] + i + 1;
                branches.clear();
                int leaves = 0;
                for (int u = child[v]; u < child[v + 1]; ++u)
                {
                    if (u != next[v])
                    {
                        if (height[u] == 1)
                        {
                            ++leaves;
                        }
                        else
                        {
                            branches.push_back(u);
                        }
                    }
                }
                std::ranges::sort(branches, {}, [&](int u) { return height[u]; });
                const int width = branches.empty() ? 1 : height[branches.back()];
                const int at = static_cast<int>(storage.size());
                storage.resize(at + width);
                auto a = std::span(storage).subspan(at, width);
                a[0] = leaves;
                answer_[2] += Count{leaves} * (leaves - 1) / 2;
                int filled = leaves != 0;
                for (int u : branches)
                {
                    const auto b = Slice(pool).subspan(start[u], height[u]);
                    if (filled)
                    {
                        product(a.first(filled), b, 2, 1);
                    }
                    filled = height[u];
                    for (int t = 0; t < filled; ++t)
                    {
                        a[t] += b[t];
                    }
                }
                if (direct)
                {
                    product(a, Slice(pool).subspan(base, height[v] - 1), 2, 1);
                }
                else
                {
                    groups.push_back({i, a});
                }
                for (int t = 0; t < width; ++t)
                {
                    pool[base + t] += a[t];
                    // 横枝から分岐点までの距離は t+1。経路の両側へ区間加算する。
                    difference_[t + 1] += a[t];
                    difference_[t + i + 2] -= a[t];
                    if (!direct)
                    {
                        difference_[t + 2] += a[t];
                        difference_[t + height[v] + 1] -= a[t];
                    }
                }
            }
            if (!direct)
            {
                across(groups);
            }
            // 経路内の距離 d の対は length-d 個。
            for (int t = 1; t < length; ++t)
            {
                answer_[t] += length - t;
            }
        }
        for (int i = 1; i < n; ++i)
        {
            difference_[i] += difference_[i - 1];
            answer_[i] += difference_[i];
        }
        return std::move(answer_);
    }
};
} // namespace detail

inline std::vector<std::int64_t> tree_distance_frequency(const Graph &graph)
{
    detail::check_tree_distance_frequency_size(graph.size());
    return detail::TreeDistanceCounter<>{}.run(graph);
}

inline std::vector<std::int64_t> tree_distance_frequency(int n, std::span<const std::pair<int, int>> edges)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n < 0 || edges.size() != static_cast<std::size_t>(std::max(n, 1) - 1))
    {
        throw std::invalid_argument("tree_distance_frequency: invalid tree size");
    }
#endif
    detail::check_tree_distance_frequency_size(n);
    struct Adjacency
    {
        std::vector<int> begin, neighbors;
        std::size_t size() const { return begin.size() - 1; }
        std::span<const int> operator[](int v) const
        {
            return std::span(neighbors).subspan(begin[v], begin[v + 1] - begin[v]);
        }
    };
    Adjacency graph;
    graph.begin.resize(n + 1);
    graph.neighbors.resize(2 * edges.size());
    for (auto [a, b] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (a < 0 || a >= n || b < 0 || b >= n)
        {
            throw std::invalid_argument("tree_distance_frequency: endpoint out of range");
        }
#endif
        ++graph.begin[a];
        ++graph.begin[b];
    }
    // 累積した終端から逆に詰めると、書き込み後に各頂点の先頭位置が残る。
    for (int i = 1; i <= n; ++i)
    {
        graph.begin[i] += graph.begin[i - 1];
    }
    for (auto [a, b] : edges)
    {
        graph.neighbors[--graph.begin[a]] = b;
        graph.neighbors[--graph.begin[b]] = a;
    }
    return detail::TreeDistanceCounter<>{}.run(graph);
}

#endif
