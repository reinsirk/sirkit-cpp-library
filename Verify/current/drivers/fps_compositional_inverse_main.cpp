// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/unsigned_batch_io.hpp"
#include "Verify/current/common/unsigned_decimal_line.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

int main()
{
    static verify_unsigned_batch::Reader input;
    std::uint32_t size{};
    if (!input.read({&size, 1}))
    {
        return 0;
    }
    std::vector<std::uint32_t> coefficients(size);
    if (!input.read<true>(std::span{coefficients}))
    {
        return 1;
    }
    const auto inverse = sirkit::fps_compositional_inverse(sirkit::FormalPowerSeries(std::move(coefficients)), size);
    return !verify_unsigned_line(size, [&](std::size_t i) { return inverse.coefficients()[i]; });
}
