// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <algorithm>
#include <cstdint>
#include <vector>

int main()
{
    int n{}, q{};
    verify_in >> n >> q;
    std::vector<std::uint32_t> values(n);
    for (auto &value : values)
    {
        verify_in >> value;
    }
    using Index = WaveletMatrix<std::uint32_t>;
    const Index matrix(values);
    // 小さな列では1件ずつ読み、長い列では一定件数ずつまとめて処理する。
    if (n < 128)
    {
        while (q--)
        {
            int left{}, right{};
            std::uint32_t value{};
            verify_in >> left >> right >> value;
            verify_out << matrix.rank(value, left, right) << '\n';
        }
        return 0;
    }
    constexpr int batch = 384;
    std::vector<Index::RankQuery> queries;
    queries.reserve(std::min(q, batch));
    while (q > 0)
    {
        const int count = std::min(q, batch);
        queries.resize(count);
        for (auto &query : queries)
        {
            verify_in >> query.left >> query.right >> query.value;
        }
        for (const auto answer : matrix.rank_batch(queries))
        {
            verify_out << answer << '\n';
        }
        q -= count;
    }
}
