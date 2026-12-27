#ifndef SIRKIT_INCREMENTAL_APSP_DEFINED
#define SIRKIT_INCREMENTAL_APSP_DEFINED

namespace detail
{
inline constexpr std::int64_t IncrementalAPSPUnreachable(int vertices) noexcept
{
    // 非負重みの最短路は単純路を選べるので、辺は高々vertices-1本。
    const auto bound = static_cast<std::uint64_t>(std::max(1, vertices) - 1) *
                       std::numeric_limits<std::uint32_t>::max();
    return bound < static_cast<std::uint64_t>(kInf) ? kInf : std::numeric_limits<std::int64_t>::max();
}
}

struct IncrementalAPSPEdge
{
    int from, to;
    std::uint32_t weight;
};

class IncrementalAPSP
{
public:
    explicit IncrementalAPSP(int n, std::span<const IncrementalAPSPEdge> edges = {}, bool undirected = false)
        : undirected_(undirected)
    {
        if (n < 0)
        {
            throw std::invalid_argument("incremental APSP: negative vertex count");
        }
        absent_ = detail::IncrementalAPSPUnreachable(n);
        distance_.assign(n, std::vector<std::int64_t>(n, absent_));
        columns_.resize(n);
        has_incoming_.resize(n);
        if (edges.empty())
        {
            for (int u = 0; u < n; ++u)
            {
                distance_[u][u] = 0;
            }
            return;
        }
        build_nearest(edges);
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return distance_.size();
    }

    void add_edge(int from, int to, std::uint32_t weight)
    {
        check_vertex(from);
        check_vertex(to);
        if (distance_[from][to] <= weight)
        {
            return;
        }
        if (undirected_)
        {
            add_undirected(from, to, weight);
        }
        else
        {
            add_arc(from, to, weight);
        }
    }

    [[nodiscard]] std::optional<std::int64_t> distance(int from, int to) const
    {
        check_vertex(from);
        check_vertex(to);
        const auto value = distance_[from][to];
        if (value == absent_)
        {
            return std::nullopt;
        }
        return value;
    }

private:
    struct Arc
    {
        int to = -1;
        std::uint32_t weight = 0;
    };
    std::int64_t absent_ = kInf;
    bool undirected_;
    std::vector<std::vector<std::int64_t>> distance_;
    std::vector<int> columns_;
    std::vector<bool> has_incoming_;

    bool prefer_descending(std::span<const IncrementalAPSPEdge> edges)
    {
        const int n = static_cast<int>(size());
        if (undirected_ || edges.size() >= static_cast<std::uint64_t>(n) * n / 4)
        {
            return false;
        }
        // 中継点 k までの距離が有限の行を数える。降順で直通以外の行を調べるのは
        // k より大きい頂点から k に入る辺がある場合だけ。入辺の印は構築後も使える。
        std::uint64_t upper = static_cast<std::uint64_t>(n) + edges.size();
        std::fill(columns_.begin(), columns_.end(), n);
        for (const auto &[u, v, weight] : edges)
        {
            if (u < v)
            {
                columns_[u] = std::min(columns_[u], v);
            }
            if (u > v && !has_incoming_[v])
            {
                has_incoming_[v] = true;
                upper += size();
            }
        }
        // 昇順では番号が増え続ける経路上の全頂点を中継点として調べる。
        // 各始点から1本ずつたどったときの長さを足し、行数の下界を求める。
        std::uint64_t lower = 0;
        for (int u = n - 1; u >= 0; --u)
        {
            const int v = columns_[u];
            columns_[u] = v == n ? 0 : columns_[v] + 1;
            lower += static_cast<std::uint64_t>(columns_[u]);
        }
        return lower > 2 * upper;
    }

    void reset_rows()
    {
        for (std::size_t u = 0; u < size(); ++u)
        {
            // 部分グラフで埋めた行だけ、追加候補の印も含めて元に戻す。
            if (distance_[u][u] == 0)
            {
                std::fill(distance_[u].begin(), distance_[u].end(), absent_);
            }
            distance_[u][u] = 0;
        }
    }

    bool try_incoming(std::span<const IncrementalAPSPEdge> edges)
    {
        // 出辺が多くても、逆向きなら行き先が高々1つになる場合がある。
        std::vector<Arc> incoming(size());
        for (const auto &[u, v, weight] : edges)
        {
            if (u == v)
            {
                continue;
            }
            auto &arc = incoming[v];
            if (arc.to >= 0 && arc.to != u)
            {
                return false;
            }
            if (arc.to < 0 || weight < arc.weight)
            {
                arc = {u, weight};
            }
        }
        reset_rows();
        for (int v = 0; v < static_cast<int>(size()); ++v)
        {
            has_incoming_[v] = incoming[v].to >= 0;
            // 終点を固定し、先行頂点をたどって列を埋める。閉路では2度目の訪問で止まる。
            int u = v;
            while (incoming[u].to >= 0 && distance_[incoming[u].to][v] == absent_)
            {
                const auto [p, weight] = incoming[u];
                distance_[p][v] = distance_[u][v] + weight;
                u = p;
            }
        }
        return true;
    }

    void build_floyd(std::span<const Arc> nearest, std::span<const IncrementalAPSPEdge> pending,
                     std::span<const IncrementalAPSPEdge> edges, std::size_t first, bool extended)
    {
        const int n = static_cast<int>(size());
        const bool reverse = prefer_descending(edges);
        // 判定済みの辺が少ないときは完全グラフ用の高速化を保つ。
        // 拡張した森の辺や降順を選ぶ根拠の経路も、元の辺を残せば欠けない。
        if (!reverse && !extended && first >= edges.size() / 2)
        {
            edges = edges.subspan(first);
        }
        reset_rows();
        const auto insert = [&](int u, int v, std::int64_t w)
        {
            has_incoming_[v] = true;
            if (reverse)
            {
                u = n - 1 - u;
                v = n - 1 - v;
            }
            distance_[u][v] = std::min(distance_[u][v], w);
            if (undirected_)
            {
                has_incoming_[u] = true;
                distance_[v][u] = std::min(distance_[v][u], w);
            }
        };
        // すでに最軽辺の経路で置き換えた辺は、ここでも省ける。
        for (int u = 0; u < n; ++u)
        {
            if (nearest[u].to >= 0)
            {
                insert(u, nearest[u].to, nearest[u].weight);
            }
        }
        for (const auto &[u, v, weight] : pending)
        {
            insert(u, v, weight);
        }
        for (const auto &[u, v, weight] : edges)
        {
            insert(u, v, weight);
        }
        FloydWarshall(distance_, absent_);
        if (reverse)
        {
            std::reverse(distance_.begin(), distance_.end());
            for (auto &row : distance_)
            {
                std::reverse(row.begin(), row.end());
            }
        }
    }

    using Forest = std::vector<std::vector<Arc>>;

    bool build_forest(std::span<const Arc> nearest, std::span<const IncrementalAPSPEdge> edges, Forest &forest)
    {
        const int n = static_cast<int>(size());
        forest.resize(n);
        int components = n;
        // columns_ を一時的に連結成分の親配列に使う。
        for (int u = 0; u < n; ++u)
        {
            columns_[u] = u;
        }
        const auto root = [&](int u)
        {
            while (columns_[u] != u)
            {
                columns_[u] = columns_[columns_[u]];
                u = columns_[u];
            }
            return u;
        };
        const auto link = [&](int u, int v, std::uint32_t weight)
        {
            const int a = root(u), b = root(v);
            if (a != b)
            {
                columns_[a] = b;
                forest[u].push_back({v, weight});
                forest[v].push_back({u, weight});
                --components;
            }
        };
        // 同じ重みなら入力順。閉路でこの順序が最大の辺は両端で選ばれず、森になる。
        for (int u = 0; u < n; ++u)
        {
            const auto [v, weight] = nearest[u];
            if (v >= 0)
            {
                link(u, v, weight);
            }
        }
        // その森に別成分を結ぶ辺を加える。木の上では重みを足すだけで距離が決まる。
        const int initial = components;
        for (const auto &[u, v, weight] : edges)
        {
            if (components == 1)
            {
                break;
            }
            link(u, v, weight);
        }
        return initial != components;
    }

    void build_row(int s, std::span<const Arc> nearest, const Forest &forest)
    {
        auto &row = distance_[s];
        row[s] = 0;
        if (!undirected_)
        {
            // 各頂点の行き先は高々1つ。閉路では2度目の訪問を打ち切る。
            int u = s;
            while (nearest[u].to >= 0 && row[nearest[u].to] == absent_)
            {
                const auto [v, weight] = nearest[u];
                row[v] = row[u] + weight;
                u = v;
            }
            return;
        }
        columns_[0] = s;
        int count = 1;
        for (int i = 0; i < count; ++i)
        {
            const int u = columns_[i];
            for (const auto [v, weight] : forest[u])
            {
                if (row[v] == absent_)
                {
                    row[v] = row[u] + weight;
                    columns_[count++] = v;
                }
            }
        }
    }

    void build_nearest(std::span<const IncrementalAPSPEdge> edges)
    {
        const int n = static_cast<int>(size());
        std::vector<Arc> nearest(n);
        const auto consider = [&](int from, int to, std::uint32_t weight)
        {
            auto &arc = nearest[from];
            if (arc.to < 0 || weight < arc.weight)
            {
                arc = {to, weight};
            }
        };
        for (const auto &[u, v, weight] : edges)
        {
            check_vertex(u);
            check_vertex(v);
            if (u == v)
            {
                continue;
            }
            consider(u, v, weight);
            if (undirected_)
            {
                consider(v, u, weight);
            }
        }

        Forest forest;
        const bool extended = undirected_ && build_forest(nearest, edges, forest);
        // 必要になった行だけ計算する。追加候補が多ければ全行を埋める前に切り替える。
        const auto limit = std::max<std::size_t>(1, size() / (undirected_ ? 16 : 8));
        // 疎な無向グラフなら全候補を残しても O(n) 本。少数の近道だけで切り替えない。
        const bool sparse_undirected = undirected_ && edges.size() <= size() + size() / 2;
        std::vector<IncrementalAPSPEdge> pending;
        std::vector<std::int64_t> saved;
        pending.reserve(limit);
        saved.reserve(limit);
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            auto [u, v, weight] = edges[i];
            if (undirected_ && u > v)
            {
                std::swap(u, v);
            }
            if (nearest[u].to == v || (undirected_ && nearest[v].to == u))
            {
                continue;
            }
            if (distance_[u][u] == absent_)
            {
                build_row(u, nearest, forest);
            }
            // 計算済みの行に限り、負の値で同じ端点の候補番号を記録する。
            // 符号なしで比較すれば、記録済みの候補は必ず次の重み比較に進む。
            auto &upper = distance_[u][v];
            if (static_cast<std::uint64_t>(upper) <= weight)
            {
                continue;
            }
            if (upper < 0)
            {
                auto &best = pending[static_cast<std::size_t>(-upper - 1)].weight;
                best = std::min(best, weight);
            }
            else
            {
                if (pending.size() == limit && !sparse_undirected)
                {
                    if (!undirected_ && edges.size() <= size() && try_incoming(edges))
                    {
                        return;
                    }
                    build_floyd(nearest, pending, edges, i, extended);
                    return;
                }
                pending.push_back({u, v, weight});
                saved.push_back(upper);
                upper = -static_cast<std::int64_t>(pending.size());
            }
        }
        for (std::size_t i = 0; i < pending.size(); ++i)
        {
            distance_[pending[i].from][pending[i].to] = saved[i];
        }
        for (int u = 0; u < n; ++u)
        {
            if (distance_[u][u] == absent_)
            {
                build_row(u, nearest, forest);
            }
            if (nearest[u].to >= 0)
            {
                // 無向なら辺を持つ各頂点 u が、自分に入る向きの辺も1本選んでいる。
                has_incoming_[undirected_ ? u : nearest[u].to] = true;
            }
        }
        // 短縮幅の大きい辺から追加する。同じ端点の多重辺なら最も軽い辺が先になる。
        std::ranges::sort(pending, {}, [&](const IncrementalAPSPEdge &edge)
        {
            return static_cast<std::int64_t>(edge.weight) - distance_[edge.from][edge.to];
        });
        for (const auto &[u, v, weight] : pending)
        {
            add_edge(u, v, weight);
        }
    }

    void check_vertex([[maybe_unused]] int vertex) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (vertex < 0 || static_cast<std::size_t>(vertex) >= size())
        {
            throw std::out_of_range("incremental APSP: vertex out of range");
        }
#endif
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
    [[gnu::target("avx2")]]
    static std::size_t relax_avx2(std::span<std::int64_t> row, std::span<const std::int64_t> suffix,
                                  std::size_t first, std::size_t last, std::int64_t prefix) noexcept
    {
        const auto cost = _mm256_set1_epi64x(prefix);
        for (; first + 4 <= last; first += 4)
        {
            auto *out = reinterpret_cast<__m256i *>(row.data() + first);
            const auto old = _mm256_loadu_si256(out);
            const auto tail = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(suffix.data() + first));
            // 和は符号付き64ビットを超え得る。非負の2数の差なら必ず収まる。
            const auto improve = _mm256_cmpgt_epi64(_mm256_sub_epi64(old, cost), tail);
            const auto next = _mm256_blendv_epi8(old, _mm256_add_epi64(cost, tail), improve);
            _mm256_storeu_si256(out, next);
        }
        return first;
    }
#endif

    static void relax_span(std::span<std::int64_t> row, std::span<const std::int64_t> suffix,
                           std::size_t first, std::size_t last, std::uint64_t prefix) noexcept
    {
        for (auto j = first; j < last; ++j)
        {
            const auto candidate = prefix + static_cast<std::uint64_t>(suffix[j]);
            row[j] = static_cast<std::int64_t>(std::min<std::uint64_t>(row[j], candidate));
        }
    }

    // 候補は昇順または降順。全行に共通の走査方法を決めてから、各行を更新する。
    template <class Rows>
    static void relax_columns(std::span<const int> columns, std::span<const std::int64_t> suffix, Rows each_row)
    {
        const auto [lo, hi] = std::minmax(columns.front(), columns.back());
        const auto width = static_cast<std::size_t>(hi - lo + 1);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
        // 4列ずつ2回以上まとめて比較できるなら、候補間の列も含めて連続して読む。
        if (width >= 8 && width <= 2 * columns.size() && __builtin_cpu_supports("avx2"))
        {
            each_row([&](auto &row, std::uint64_t prefix)
            {
                const auto first = relax_avx2(row, suffix, lo, hi + 1, static_cast<std::int64_t>(prefix));
                relax_span(row, suffix, first, hi + 1, prefix);
            });
            return;
        }
#endif
        if (width == columns.size())
        {
            each_row([&](auto &row, std::uint64_t prefix)
            {
                relax_span(row, suffix, lo, hi + 1, prefix);
            });
            return;
        }
        each_row([&](auto &row, std::uint64_t prefix)
        {
            for (const int j : columns)
            {
                const auto candidate = prefix + static_cast<std::uint64_t>(suffix[j]);
                row[j] = static_cast<std::int64_t>(std::min<std::uint64_t>(row[j], candidate));
            }
        });
    }

    void add_undirected(int from, int to, std::int64_t weight)
    {
        if (!has_incoming_[from] || !has_incoming_[to])
        {
            // 孤立点を結ぶときに変わるのは、その点を端点とする距離だけ。
            if (has_incoming_[from])
            {
                std::swap(from, to);
            }
            if (!has_incoming_[to])
            {
                distance_[from][to] = distance_[to][from] = weight;
            }
            else
            {
                const auto &suffix = distance_[to];
                auto &row = distance_[from];
                for (std::size_t j = 0; j < size(); ++j)
                {
                    // suffix[from] を書き換えた後でも対角成分は必ず比較で落ちる。
                    if (suffix[j] < row[j] - weight)
                    {
                        row[j] = distance_[j][from] = suffix[j] + weight;
                    }
                }
            }
            has_incoming_[from] = has_incoming_[to] = true;
            return;
        }
        const auto &a = distance_[from], &b = distance_[to];
        // 両側の候補は重ならない。両端から詰めれば n 要素で収まる。
        std::size_t count = 0, start = size();
        for (std::size_t i = 0; i < size(); ++i)
        {
            if (a[i] < b[i] - weight)
            {
                columns_[count++] = static_cast<int>(i);
            }
            else if (b[i] < a[i] - weight)
            {
                columns_[--start] = static_cast<int>(i);
            }
        }
        // 変化するのは左側と右側を結ぶ距離だけ。a[i] と b[j] は最後まで変わらない。
        const std::span<const int> left(columns_.data(), count), right(columns_.data() + start, size() - start);
        relax_columns(right, b, [&](auto relax)
        {
            for (const int i : left)
            {
                relax(distance_[i], static_cast<std::uint64_t>(a[i] + weight));
            }
        });
        relax_columns(left, a, [&](auto relax)
        {
            for (const int j : right)
            {
                relax(distance_[j], static_cast<std::uint64_t>(b[j] + weight));
            }
        });
    }

    void add_arc(int from, int to, std::int64_t weight)
    {
        has_incoming_[to] = true;
        // 非負重みではtoから出る最短路は変わらない。suffixの行は読み取り専用で使える。
        const auto &suffix = distance_[to];
        if (!has_incoming_[from])
        {
            relax_span(distance_[from], suffix, 0, size(), static_cast<std::uint64_t>(weight));
            return;
        }
        const auto &source = distance_[from];
        // d(from,j)が新しい辺で縮まらない列は、どの始点からも縮まらない。
        std::size_t count = 0;
        for (std::size_t j = 0; j < source.size(); ++j)
        {
            if (suffix[j] < source[j] - weight)
            {
                columns_[count++] = static_cast<int>(j);
            }
        }
        // 新しい辺はd(from,to)を縮めるため、少なくともtoが候補に入る。
        if (count == 1)
        {
            for (auto &row : distance_)
            {
                if (row[from] < row[to] - weight)
                {
                    row[to] = row[from] + weight;
                }
            }
            return;
        }
        relax_columns({columns_.data(), count}, suffix, [&](auto relax)
        {
            for (auto &row : distance_)
            {
                if (row[from] < row[to] - weight)
                {
                    relax(row, static_cast<std::uint64_t>(row[from] + weight));
                }
            }
        });
    }
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
