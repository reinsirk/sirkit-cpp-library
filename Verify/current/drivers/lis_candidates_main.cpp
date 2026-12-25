// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <vector>

int main()
{
    int tests = 0;
    verify_in >> tests;
    for (int t = 0; t < tests; ++t)
    {
        std::size_t n = 0;
        verify_in >> n;
        std::vector<int> values(n);
        for (auto &value : values)
        {
            verify_in >> value;
        }
        const auto [idx, cand] = sirkit::lis_candidates(values);
        std::size_t count = 0;
        for (const auto &layer : cand)
        {
            count += layer.size();
        }
        verify_out << count << '\n';
        for (std::size_t i = 0; i < n; ++i)
        {
            if (idx[i] >= 0)
            {
                verify_out << i + 1 << (--count == 0 ? '\n' : ' ');
            }
        }
    }
}
