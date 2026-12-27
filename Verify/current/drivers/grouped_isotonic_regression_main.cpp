// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <numeric>
#include <utility>
#include <vector>

int main()
{
    int n{};
    verify_in >> n;
    std::array<std::vector<std::int64_t>, 8> by_color;
    for (int i = 0; i < n; ++i)
    {
        int x{}, color{};
        verify_in >> x >> color;
        by_color[color - 1].push_back(x);
    }
    std::vector<std::vector<std::int64_t>> groups;
    std::vector<int> sizes;
    for (auto &x : by_color)
    {
        if (!x.empty())
        {
            std::sort(x.begin(), x.end());
            for (int i = 0; i < static_cast<int>(x.size()); ++i)
            {
                x[i] -= i;
            }
            sizes.push_back(static_cast<int>(x.size()));
            groups.push_back(std::move(x));
        }
    }
    const sirkit::GroupedIsotonicL1 model(std::move(groups));
    std::vector<std::size_t> order(model.size());
    std::iota(order.begin(), order.end(), 0);
    std::vector<sirkit::GroupedIsotonicL1::Term> terms(order.size());
    auto answer = std::numeric_limits<std::uint64_t>::max();
    do
    {
        int offset = 0;
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            terms[i] = {order[i], -offset};
            offset += sizes[order[i]];
        }
        answer = std::min(answer, model.minimum_cost(terms));
    } while (std::next_permutation(order.begin(), order.end()));
    verify_out << answer << '\n';
}
