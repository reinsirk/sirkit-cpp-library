// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstdint>
#include <cstdlib>
#include <vector>

int main()
{
    int n{}, k{};
    verify_in >> n >> k;
    std::vector<std::int64_t> sum(n + 1), moment(n + 1);
    for (int i = 1; i <= n; ++i)
    {
        std::int64_t p{};
        verify_in >> p;
        sum[i] = sum[i - 1] + p;
        moment[i] = moment[i - 1] + p * i;
    }

    const auto result = sirkit::fixed_link_monge_shortest_path(n + 2, k + 1, [&](int from, int to) -> std::int64_t {
        if (to == n + 1)
        {
            if (from == 0)
            {
                // この辺は不等式の右辺にだけ現れ、選択点がある経路では使わない。
                return 2 * n * sum[n];
            }
            return moment[n] - moment[from] - from * (sum[n] - sum[from]);
        }
        if (from == 0)
        {
            return to * sum[to - 1] - moment[to - 1];
        }
        const int mid = (from + to) / 2;
        const auto left = (moment[mid] - moment[from]) - from * (sum[mid] - sum[from]);
        const auto right = to * (sum[to - 1] - sum[mid]) - (moment[to - 1] - moment[mid]);
        return left + right;
    });

    // 復元した選択点に対して、各位置から最も近い点までの距離を集計する。
    std::int64_t answer = 0;
    int center = 1;
    for (int i = 1; i <= n; ++i)
    {
        while (center < k && 2 * i > result.vertices[center] + result.vertices[center + 1])
        {
            ++center;
        }
        answer += std::abs(i - result.vertices[center]) * (sum[i] - sum[i - 1]);
    }
    verify_out << answer << '\n';
}
