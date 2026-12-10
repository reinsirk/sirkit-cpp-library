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
        for (int vertex = 0; vertex < n; ++vertex)
        {
            distance_[vertex][vertex] = 0;
        }
        for (const auto &[u, v, weight] : edges)
        {
            check_vertex(u);
            check_vertex(v);
            const auto w = static_cast<std::int64_t>(weight);
            has_incoming_[v] = true;
            distance_[u][v] = std::min(distance_[u][v], w);
            if (undirected)
            {
                has_incoming_[u] = true;
                distance_[v][u] = std::min(distance_[v][u], w);
            }
        }
        if (!edges.empty())
        {
            FloydWarshall(distance_, absent_);
        }
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return distance_.size();
    }

    void add_edge(int from, int to, std::uint32_t weight)
    {
        check_vertex(from);
        check_vertex(to);
        add_arc(from, to, weight);
        if (undirected_)
        {
            add_arc(to, from, weight);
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
    std::int64_t absent_ = kInf;
    bool undirected_;
    std::vector<std::vector<std::int64_t>> distance_;
    std::vector<int> columns_;
    std::vector<bool> has_incoming_;

    void check_vertex([[maybe_unused]] int vertex) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (vertex < 0 || static_cast<std::size_t>(vertex) >= size())
        {
            throw std::out_of_range("incremental APSP: vertex out of range");
        }
#endif
    }

    static void relax_span(std::span<std::int64_t> row, std::span<const std::int64_t> suffix,
                           std::size_t first, std::size_t last, std::uint64_t prefix) noexcept
    {
        for (auto j = first; j < last; ++j)
        {
            const auto candidate = prefix + static_cast<std::uint64_t>(suffix[j]);
            row[j] = static_cast<std::int64_t>(std::min<std::uint64_t>(row[j], candidate));
        }
    }

    void add_arc(int from, int to, std::int64_t weight)
    {
        if (distance_[from][to] <= weight)
        {
            return;
        }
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
        const auto first = static_cast<std::size_t>(columns_.front());
        const bool contiguous = static_cast<std::size_t>(columns_[count - 1]) - first + 1 == count;
        for (auto &row : distance_)
        {
            if (row[from] >= row[to] - weight)
            {
                continue;
            }
            const auto prefix = static_cast<std::uint64_t>(row[from] + weight);
            if (contiguous)
            {
                relax_span(row, suffix, first, first + count, prefix);
                continue;
            }
            for (std::size_t k = 0; k < count; ++k)
            {
                const int j = columns_[k];
                const auto candidate = prefix + static_cast<std::uint64_t>(suffix[j]);
                row[j] = static_cast<std::int64_t>(std::min<std::uint64_t>(row[j], candidate));
            }
        }
    }
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
