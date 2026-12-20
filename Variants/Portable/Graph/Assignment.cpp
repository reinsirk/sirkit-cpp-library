// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Assignment.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/assignment.md
//
// API一覧
// minimum_assignment(cost): n×m (n≤m) の全行に異なる列を割り当て、合計費用を最小化する。
// AssignmentResult{cost,column}: 最小費用と各行の割当列。空行列なら費用0・空列。
// |cost[i][j]|≤INT64_MAX/(2*(n+1)+1)。O(n²m)時間・O(n+m)追加領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_ASSIGNMENT_DEFINED
#define SIRKIT_ASSIGNMENT_DEFINED

struct AssignmentResult
{
    std::int64_t cost;
    std::vector<std::size_t> column;
};

inline AssignmentResult minimum_assignment(std::span<const std::vector<std::int64_t>> cost)
{
    const auto rows = cost.size();
    if (rows == 0)
    {
        return {0, {}};
    }
    const auto cols = cost.front().size();
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    if (rows > cols)
    {
        throw std::length_error("minimum_assignment: unsupported dimensions");
    }
    const auto limit = kMax / (2 * static_cast<std::int64_t>(rows) + 3);
    std::vector<std::int64_t> row_price(rows + 1);
    std::vector<std::size_t> matched_row(cols + 1), pending;
    pending.reserve(rows);
    std::size_t index = 0;
    for (const auto &row : cost)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (row.size() != cols)
        {
            throw std::invalid_argument("minimum_assignment: ragged matrix");
        }
#endif
        auto minimum = kMax;
        for (auto value : row)
        {
            if (value < -limit || value > limit)
            {
                throw std::overflow_error("minimum_assignment: cost outside supported range");
            }
            minimum = std::min(minimum, value);
        }
        // Row minima and zero column prices give a feasible dual.
        // Seed it with disjoint tight edges. Augmentations may reassign them.
        ++index;
        row_price[index] = minimum;
        std::size_t column = 0;
        for (; column < cols; ++column)
        {
            if (row[column] == minimum && matched_row[column + 1] == 0)
            {
                break;
            }
        }
        if (column == cols)
        {
            pending.push_back(index);
        }
        else
        {
            matched_row[column + 1] = index;
        }
    }

    std::vector<std::int64_t> column_price(cols + 1), distance(cols + 1);
    std::vector<std::size_t> previous(cols + 1);
    std::vector<unsigned char> used(cols + 1);
    // In a square assignment every column is used. Raise the price of
    // each free column to its smallest slack, keeping all matched edges tight.
    if (rows == cols && !pending.empty())
    {
        for (const auto i : matched_row)
        {
            used[i] = 1;
        }
        for (std::size_t j = 1; j <= cols; ++j)
        {
            if (matched_row[j] != 0)
            {
                continue;
            }
            auto slack = kMax;
            std::size_t best = 0;
            for (std::size_t i = 1; i <= rows; ++i)
            {
                const auto value = cost[i - 1][j - 1] - row_price[i];
                if (value < slack || (value == slack && !used[i]))
                {
                    slack = value;
                    best = i;
                }
            }
            column_price[j] = slack;
            if (!used[best])
            {
                matched_row[j] = best;
                used[best] = 1;
            }
        }
        std::erase_if(pending, [&](std::size_t i) { return used[i] != 0; });
    }
    for (const auto row : pending)
    {
        matched_row[0] = row;
        std::fill(distance.begin() + 1, distance.end(), kMax);
        std::fill(used.begin(), used.end(), 0);
        std::size_t column = 0;
        distance[0] = 0;
        do
        {
            used[column] = 1;
            const auto active_row = matched_row[column];
            std::size_t next_column = 0;
            auto closest = kMax;
            for (std::size_t candidate = 1; candidate <= cols; ++candidate)
            {
                if (used[candidate])
                {
                    continue;
                }
                const auto trial = distance[column] + (cost[active_row - 1][candidate - 1] -
                                     row_price[active_row] - column_price[candidate]);
                if (trial < distance[candidate])
                {
                    previous[candidate] = column;
                    distance[candidate] = trial;
                }
                if (distance[candidate] < closest)
                {
                    closest = distance[candidate];
                    next_column = candidate;
                }
            }
            column = next_column;
        } while (matched_row[column] != 0);

        // Settle prices once per augmentation. A visited column entered
        // the tree at distance[k], so it receives only the remaining change.
        for (std::size_t k = 0; k <= cols; ++k)
        {
            if (used[k])
            {
                const auto change = distance[column] - distance[k];
                row_price[matched_row[k]] += change;
                column_price[k] -= change;
            }
        }
        do
        {
            const auto predecessor = previous[column];
            matched_row[column] = matched_row[predecessor];
            column = predecessor;
        } while (column != 0);
    }

    AssignmentResult result{0, std::vector<std::size_t>(rows)};
    for (std::size_t column = 1; column <= cols; ++column)
    {
        const auto row = matched_row[column];
        if (row != 0)
        {
            result.column[row - 1] = column - 1;
            result.cost += cost[row - 1][column - 1];
        }
    }
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
