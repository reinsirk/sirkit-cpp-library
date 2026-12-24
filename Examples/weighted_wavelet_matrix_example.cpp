// SPDX-License-Identifier: CC0-1.0
#include "../DataStructure/Weighted_Wavelet_Matrix.cpp"

#include <cassert>
#include <cstdint>
#include <vector>

int main()
{
    const std::vector<int> keys{3, 1, 3, -2};
    const std::vector<std::int64_t> weights{8, 10, -4, 7};
    const sirkit::WeightedWaveletMatrix<int> matrix(keys, weights);
    const auto [count, total] = matrix.count_sum_less_equal(0, 4, 1);
    assert(count == 2 && total == 17);
    assert(matrix.sum(0, 4) == 21);

    const auto selected = matrix.kth_smallest(0, 4, 2);
    const auto group = matrix.count_sum_equal(0, 4, selected);
    assert(selected == 3 && group.first == 2 && group.second == 4);

    const auto prefix = matrix.partition_prefix_by_key(0, 4, [](int, const auto &sum)
    {
        return sum.second <= 18;
    });
    assert(prefix.first_rejected == 3 && prefix.accepted.first == 2 && prefix.accepted.second == 17);
}
