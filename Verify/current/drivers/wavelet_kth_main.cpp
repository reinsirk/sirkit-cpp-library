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
    // 一度に保持する照会数を抑え、各段のビット列を使い回す。
    constexpr int batch = 384;
    std::vector<Index::KthQuery> queries;
    queries.reserve(std::min(q, batch));
    while (q > 0)
    {
        const int count = std::min(q, batch);
        queries.resize(count);
        for (auto &query : queries)
        {
            verify_in >> query.left >> query.right >> query.k;
        }
        for (const auto answer : matrix.kth_smallest_batch(queries))
        {
            verify_out << answer << '\n';
        }
        q -= count;
    }
}
