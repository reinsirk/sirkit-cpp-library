// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <vector>

int main()
{
    std::size_t n{};
    verify_in >> n;
    std::vector<std::size_t> scores(n);
    for (auto &score : scores)
    {
        verify_in >> score;
    }
    const SubsetSumTable sums(scores);
    verify_out << sums.count() << '\n';
}
