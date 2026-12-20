// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include "Verify/current/common/unsigned_decimal_input.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
using Operation = sirkit::PointSetRangeFrequencyOperation<std::uint32_t>;

Operation read_operation(VerifyUnsignedDecimalInput &input)
{
    // 添字と区間端は20万以下。代入値と照会値は10桁まで読む。
    const auto type = input.next<true>();
    const auto first = input.next<true>();
    if (type == 0)
    {
        return Operation::set(first, input.next());
    }
    const auto last = input.next<true>();
    return Operation::count(first, last, input.next());
}

void answer_online(VerifyUnsignedDecimalInput &input, const std::vector<std::uint32_t> &values, std::size_t q)
{
    sirkit::PointSetRangeFrequency frequency(values);
    while (q-- > 0)
    {
        const auto operation = read_operation(input);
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
    VerifyUnsignedDecimalInput input;
    const auto n = input.next<true>();
    const auto q = input.next<true>();
    std::vector<std::uint32_t> values(n);
    for (auto &value : values)
    {
        value = input.next();
    }
    if (n < 16)
    {
        answer_online(input, values, q);
        return 0;
    }
    std::vector<Operation> operations;
    operations.reserve(q);
    for (std::size_t i = 0; i < q; ++i)
    {
        operations.push_back(read_operation(input));
    }
    for (const auto answer : sirkit::point_set_range_frequencies<std::uint32_t>(values, operations))
    {
        verify_out << answer << '\n';
    }
}
