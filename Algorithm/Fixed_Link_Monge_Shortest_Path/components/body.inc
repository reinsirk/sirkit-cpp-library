#include <algorithm>
#include <cstddef>
#include <functional>
#include <numeric>
#include <optional>
#include <queue>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#ifndef SIRKIT_FIXED_LINK_MONGE_SHORTEST_PATH_DEFINED
#define SIRKIT_FIXED_LINK_MONGE_SHORTEST_PATH_DEFINED

template <class T>
struct FixedLinkMongePath
{
    T weight;
    std::vector<int> vertices;
};

namespace reinsirk::detail
{
template <class T>
struct FixedLinkChargedDistance
{
    T weight{};
    int signed_links = 0;

    FixedLinkChargedDistance operator+(const FixedLinkChargedDistance &other) const
    {
        return {static_cast<T>(weight + other.weight), signed_links + other.signed_links};
    }

    bool operator<(const FixedLinkChargedDistance &other) const
    {
        if (weight < other.weight)
        {
            return true;
        }
        return !(other.weight < weight) && signed_links < other.signed_links;
    }
};

template <class T, class Cost>
class FixedLinkMongeSolver
{
    using Path = FixedLinkMongePath<T>;

    struct Layer
    {
        int first;
        std::size_t offset;
    };

    struct Block
    {
        int first;
        int last;
        Path fewest{};
        Path most{};
    };

    struct Change
    {
        T difference;
        std::size_t block;
    };

    Cost &cost_;

    static int LinkCount(const Path &path)
    {
        return static_cast<int>(path.vertices.size()) - 1;
    }

    T EdgeWeight(int from, int to) const
    {
        return std::invoke(cost_, from, to);
    }

    Path WithWeight(std::vector<int> vertices) const
    {
        T weight{};
        for (std::size_t i = 1; i < vertices.size(); ++i)
        {
            weight = weight + EdgeWeight(vertices[i - 1], vertices[i]);
        }
        return {std::move(weight), std::move(vertices)};
    }

    Path ExtremePath(int first, int last, const T &charge, int sign) const
    {
        const auto result = monge_shortest_paths(last - first + 1, [&](int from, int to) {
            const auto weight = static_cast<T>(EdgeWeight(first + from, first + to) + charge);
            return FixedLinkChargedDistance<T>{weight, sign};
        });
        std::vector<int> vertices;
        vertices.reserve(static_cast<std::size_t>(sign * result.distances.back().signed_links) + 1);
        for (int local = last - first; local != -1; local = result.predecessors[local])
        {
            vertices.push_back(first + local);
        }
        std::reverse(vertices.begin(), vertices.end());
        return WithWeight(std::move(vertices));
    }

    Path NeighboringPath(const Path &path, int direction) const
    {
        const int count = LinkCount(path) + direction;
        const int start = path.vertices.front();
        const int end = path.vertices.back();
        std::vector<Layer> layers;
        layers.reserve(count);
        std::vector<int> predecessor;
        predecessor.reserve(2 * static_cast<std::size_t>(end - start));
        std::vector<T> previous{T{}};
        std::vector<T> distance;
        int previous_first = start;
        for (int i = 1; i <= count; ++i)
        {
            int first = end;
            int last = end;
            if (i != count)
            {
                const int boundary = direction == 1 ? i - 1 : i;
                first = std::max(start + 1, path.vertices[boundary]);
                last = std::min(end - 1, path.vertices[boundary + 1]);
            }
            // 前の層の到達可能な最初の頂点より右だけが到達可能。
            first = std::max(first, previous_first + 1);
            const auto offset = predecessor.size();
            layers.push_back({first, offset});
            const int height = last - first + 1;
            predecessor.resize(offset + height);
            distance.resize(height);
            const int width = static_cast<int>(previous.size());
            const auto evaluate = [&](int column, int row) {
                return previous[column] + EdgeWeight(previous_first + column, first + row);
            };
            const auto store = [&](int row, int column) {
                predecessor[offset + row] = previous_first + column;
                distance[row] = evaluate(column, row);
            };
            const auto scan = [&](int row, int columns) {
                int best = 0;
                for (int column = 1; column < columns; ++column)
                {
                    if (evaluate(column, row) < evaluate(best, row))
                    {
                        best = column;
                    }
                }
                store(row, best);
            };
            // 隣り合う層が端点を共有する行だけ、自分自身を候補から外す。
            const bool common_boundary = first == previous_first + width - 1;
            if (common_boundary)
            {
                scan(0, width - 1);
            }
            const int full_height = height - common_boundary;
            if (width == 1)
            {
                for (int row = common_boundary; row < height; ++row)
                {
                    store(row, 0);
                }
            }
            else if (full_height == 1)
            {
                scan(common_boundary, width);
            }
            else if (full_height > 1)
            {
                const auto minima = smawk(full_height, width, [&](int row, int current, int candidate) {
                    return evaluate(candidate, row + common_boundary) < evaluate(current, row + common_boundary);
                });
                for (int row = 0; row < full_height; ++row)
                {
                    store(row + common_boundary, minima[row]);
                }
            }
            previous_first = first;
            previous.swap(distance);
        }

        std::vector<int> vertices(static_cast<std::size_t>(count) + 1);
        vertices[count] = end;
        for (int i = count; i > 0; --i)
        {
            const auto &layer = layers[i - 1];
            vertices[i - 1] = predecessor[layer.offset + (vertices[i] - layer.first)];
        }
        return {std::move(previous.front()), std::move(vertices)};
    }

    T Adjust(std::vector<Block> &blocks, int remaining, int direction) const
    {
        const auto worse = [](const Change &left, const Change &right) {
            return right.difference < left.difference;
        };
        std::priority_queue<Change, std::vector<Change>, decltype(worse)> changes(worse);
        std::vector<Path> replacement(blocks.size());
        const auto current = [direction](Block &block) -> Path & {
            return direction == 1 ? block.most : block.fewest;
        };
        const auto schedule = [&](std::size_t i) {
            auto &block = blocks[i];
            const auto &path = current(block);
            const int count = LinkCount(path) + direction;
            if (1 <= count && count <= block.last - block.first)
            {
                replacement[i] = NeighboringPath(path, direction);
                changes.push({static_cast<T>(replacement[i].weight - path.weight), i});
            }
        };
        for (std::size_t i = 0; i < blocks.size(); ++i)
        {
            schedule(i);
        }
        for (;;)
        {
            const auto change = changes.top();
            changes.pop();
            current(blocks[change.block]) = std::move(replacement[change.block]);
            if (--remaining == 0)
            {
                // 最後に交換した2経路が同点になる加算額。
                return direction == 1 ? T{} - change.difference : change.difference;
            }
            schedule(change.block);
        }
    }

    Path UnitPath(int first, int last) const
    {
        std::vector<int> vertices(last - first + 1);
        std::iota(vertices.begin(), vertices.end(), first);
        return WithWeight(std::move(vertices));
    }

    Path ExchangePath(Path fewest, Path most, int count) const
    {
        const int offset = count - LinkCount(fewest);
        if (offset == 0)
        {
            return fewest;
        }
        if (count == LinkCount(most))
        {
            return most;
        }
        // 辺を交換しても合計費用が増えない、最初の包含を探す。
        int split = 1;
        while (fewest.vertices[split] < most.vertices[offset + split])
        {
            ++split;
        }
        std::vector<int> vertices;
        vertices.reserve(static_cast<std::size_t>(count) + 1);
        vertices.insert(vertices.end(), most.vertices.begin(), most.vertices.begin() + offset + split);
        vertices.insert(vertices.end(), fewest.vertices.begin() + split, fewest.vertices.end());
        return WithWeight(std::move(vertices));
    }

public:
    explicit FixedLinkMongeSolver(Cost &cost) : cost_(cost) {}

    Path Solve(int last, int k) const
    {
        if (k == 1)
        {
            return {EdgeWeight(0, last), {0, last}};
        }
        if (k == last)
        {
            return UnitPath(0, last);
        }

        const int count = std::min(k, last - k + 1);
        std::vector<Block> blocks;
        blocks.reserve(count);
        for (int i = 0, first = 0; i < count; ++i)
        {
            const int end = first + last / count + (i < last % count);
            blocks.push_back({first, end});
            first = end;
        }
        // 加算額が未設定なら、全区間で直通辺だけを使う。
        std::optional<T> charge;
        if (count != k)
        {
            for (auto &block : blocks)
            {
                block.fewest = UnitPath(block.first, block.last);
            }
            charge = Adjust(blocks, last - k, -1);
        }

        for (;;)
        {
            std::vector<Block> merged;
            merged.reserve((blocks.size() + 1) / 2);
            for (std::size_t i = 0; i < blocks.size(); i += 2)
            {
                merged.push_back({blocks[i].first, blocks[std::min(i + 1, blocks.size() - 1)].last});
            }
            blocks = std::move(merged);
            int fewest = 0;
            int most = 0;
            for (auto &block : blocks)
            {
                if (charge)
                {
                    block.fewest = ExtremePath(block.first, block.last, *charge, 1);
                    block.most = ExtremePath(block.first, block.last, *charge, -1);
                }
                else
                {
                    block.fewest = block.most = {EdgeWeight(block.first, block.last), {block.first, block.last}};
                }
                fewest += LinkCount(block.fewest);
                most += LinkCount(block.most);
            }
            if (most < k)
            {
                charge = Adjust(blocks, k - most, 1);
                if (blocks.size() == 1)
                {
                    return std::move(blocks.front().most);
                }
            }
            else if (fewest > k)
            {
                charge = Adjust(blocks, fewest - k, -1);
                if (blocks.size() == 1)
                {
                    return std::move(blocks.front().fewest);
                }
            }
            else if (blocks.size() == 1)
            {
                return ExchangePath(std::move(blocks.front().fewest), std::move(blocks.front().most), k);
            }
        }
    }
};
} // namespace reinsirk::detail

template <class Cost, class T = std::remove_cvref_t<std::invoke_result_t<Cost &, int, int>>>
    requires (!std::is_integral_v<T> || std::is_signed_v<T>)
FixedLinkMongePath<T> fixed_link_monge_shortest_path(int n, int k, Cost cost)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n <= 0 || k < 0 || k >= n || (k == 0 && n != 1))
    {
        throw std::invalid_argument("fixed_link_monge_shortest_path: invalid vertex or edge count");
    }
#endif
    if (n == 1)
    {
        return {T{}, {0}};
    }
    return reinsirk::detail::FixedLinkMongeSolver<T, Cost>(cost).Solve(n - 1, k);
}

#endif
