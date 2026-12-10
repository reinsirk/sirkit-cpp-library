// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include "Verify/current/common/unsigned_block_input.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

int main()
{
    VerifyUnsignedBlockInput input;
    std::array<std::uint32_t, 2> sizes{};
    if (!input.read(sizes))
    {
        return 0;
    }
    const auto [n, q] = sizes;
    constexpr std::size_t kBatch = 1024;
    std::array<std::uint32_t, 4 * kBatch> fields;
    const auto read_rows = [&]<class Row, std::size_t... Column>(
        std::vector<Row> &rows, std::size_t count, std::index_sequence<Column...>)
    {
        constexpr auto columns = sizeof...(Column);
        rows.reserve(count);
        while (count != 0)
        {
            const auto length = std::min(kBatch, count);
            const auto data = std::span(fields).first(columns * length);
            if (!input.read(data))
            {
                return false;
            }
            for (std::size_t i = 0; i < data.size(); i += columns)
            {
                rows.push_back(Row{data[i + Column]...});
            }
            count -= length;
        }
        return true;
    };
    std::vector<RectangleSumPoint> points;
    std::vector<RectangleSumQuery> queries;
    if (!read_rows(points, n, std::make_index_sequence<3>{}) ||
        !read_rows(queries, q, std::make_index_sequence<4>{}))
    {
        return 0;
    }
    for (std::int64_t value : rectangle_sum(points, queries))
    {
        verify_out << value << '\n';
    }
}
