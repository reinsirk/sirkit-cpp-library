#include "../DataStructure/Wide_Prefix_Sum.cpp"
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    sirkit::WidePrefixSum sums(std::vector<std::int64_t>{3, 1, 4});
    sums.add(1, -2);
    assert(sums.prefix(2) == 2);
    assert(sums.sum(1, 3) == 3);

    const std::vector<std::uint32_t> values{3'000'000'000U, 2'000'000'000U};
    sirkit::WidePrefixSum<std::int64_t> wide(values);
    assert(wide.sum(0, 2) == 5'000'000'000LL);

    sirkit::WidePrefixSum<std::int64_t> squares(10, [](std::size_t i)
    {
        return static_cast<std::int64_t>(i * i);
    });
    squares.prefetch(8);
    assert(squares.prefix(8) == 140);
}
