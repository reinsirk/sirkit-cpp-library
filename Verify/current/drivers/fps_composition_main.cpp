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
    std::vector<std::uint32_t> outer(size), inner(size);
    if (!input.read(std::span{outer}))
    {
        return 1;
    }
    if (!input.read<true>(std::span{inner}))
    {
        return 1;
    }
    const auto composed = sirkit::fps_compose(sirkit::FormalPowerSeries(std::move(outer)),
                                              sirkit::FormalPowerSeries(std::move(inner)), size);
    return !verify_unsigned_line(size, [&](std::size_t i) { return composed.coefficients()[i]; });
}
