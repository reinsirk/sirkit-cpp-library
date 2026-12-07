// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
using Operation = sirkit::PointSetRangeFrequencyOperation<std::uint32_t>;

Operation read_operation()
{
    int type{};
    std::size_t first{};
    verify_in >> type >> first;
    if (type == 0)
    {
        std::uint32_t value{};
        verify_in >> value;
        return Operation::set(first, value);
    }
    std::size_t last{};
    std::uint32_t value{};
    verify_in >> last >> value;
    return Operation::count(first, last, value);
}

void answer_online(const std::vector<std::uint32_t> &values, std::size_t q)
{
    sirkit::PointSetRangeFrequency frequency(values);
    while (q-- > 0)
    {
        const auto operation = read_operation();
        if (operation.is_assignment)
        {
            frequency.set(operation.left, operation.value);
        }
        else
        {
            verify_out << frequency.count(operation.left, operation.right, operation.value) << '\n';
        }
    }
}
}

int main()
{
    std::size_t n{}, q{};
    if (!(verify_in >> n >> q))
    {
        return 0;
    }
    std::vector<std::uint32_t> values(n);
    for (auto &value : values)
    {
        verify_in >> value;
    }
    if (n < 16)
    {
        answer_online(values, q);
        return 0;
    }
    std::vector<Operation> operations;
    operations.reserve(q);
    for (std::size_t i = 0; i < q; ++i)
    {
        operations.push_back(read_operation());
    }
    for (const auto answer : sirkit::point_set_range_frequencies<std::uint32_t>(values, operations))
    {
        verify_out << answer << '\n';
    }
}
