#include "../DataStructure/Wide_Prefix_Sum.cpp"
#include <cassert>
#include <cstdint>
#include <vector>

int main()
{
    sirkit::WidePrefixSum sums(std::vector<std::int64_t>{3, 1, 4});
    sums.add(1, -2);
    assert(sums.prefix(2) == 2);
    assert(sums.sum(1, 3) == 3);
}
