// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    int n{}, limit{};
    verify_in >> n >> limit;
    std::vector<std::pair<std::int64_t, std::int64_t>> coverage(n);
    std::vector<std::int64_t> candidates;
    candidates.reserve(n);
    for (auto &[left, right] : coverage)
    {
        std::int64_t position{}, radius{};
        verify_in >> position >> radius;
        left = position - radius;
        right = position + radius;
        candidates.push_back(right);
    }
    std::ranges::sort(candidates);
    candidates.erase(std::unique(candidates.begin(), candidates.end()), candidates.end());

    std::vector<sirkit::StabbingInterval> intervals;
    intervals.reserve(n);
    for (const auto &[left, right] : coverage)
    {
        const auto begin = std::ranges::lower_bound(candidates, left) - candidates.begin();
        const auto end = std::ranges::upper_bound(candidates, right) - candidates.begin();
        intervals.push_back({static_cast<int>(begin), static_cast<int>(end), 1});
    }
    const auto result = sirkit::maximize_bounded_interval_stabbing_weight(
        static_cast<int>(candidates.size()), intervals, limit);
    verify_out << result.weight << '\n';
}
