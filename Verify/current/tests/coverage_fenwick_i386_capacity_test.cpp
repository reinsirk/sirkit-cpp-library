// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Fenwick_Tree.cpp"

#include <cassert>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

int main()
{
    static_assert(sizeof(void *) == 4);
    const auto capacity = std::vector<std::uint64_t>{}.max_size();
    const auto logical_size = capacity - 1;
    assert(logical_size >= (std::size_t{1} << 20));
    assert(logical_size <= static_cast<std::size_t>(std::numeric_limits<int>::max()));

    // 余白を入れる前の論理長は収まるが、物理長は上限を超える。
    bool rejected = false;
    try
    {
        (void)sirkit::fenwick_tree<std::uint64_t>(static_cast<int>(logical_size));
    }
    catch (const std::length_error &)
    {
        rejected = true;
    }
    assert(rejected);
}
