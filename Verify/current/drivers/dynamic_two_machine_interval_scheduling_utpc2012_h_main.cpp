// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    std::size_t n = 0, q = 0;
    verify_in >> n >> q;
    // 同じ仕事を2件ずつ登録すれば、各台で1台の最適解をそのまま選べる。
    // 逆にどちらの台も単独の最適件数を超えられない。
    std::vector<std::pair<std::int64_t, std::int64_t>> jobs(2 * n);
    for (std::size_t i = 0; i < n; ++i)
    {
        verify_in >> jobs[i].first >> jobs[i].second;
        jobs[n + i] = jobs[i];
    }
    const sirkit::DynamicTwoMachineIntervalScheduling index(jobs);
    for (std::size_t i = 0; i < q; ++i)
    {
        std::int64_t left = 0, right = 0;
        verify_in >> left >> right;
        const int both = index.max_count(left, right);
        if (both % 2 != 0)
        {
            return 1;
        }
        verify_out << both / 2 << '\n';
    }
}
