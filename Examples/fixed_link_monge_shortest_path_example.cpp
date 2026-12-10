// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Fixed_Link_Monge_Shortest_Path.cpp"

#include <cassert>
#include <cstdint>
#include <vector>

int main()
{
    const auto result = sirkit::fixed_link_monge_shortest_path(7, 3, [](int from, int to) {
        const auto length = static_cast<std::int64_t>(to - from);
        return length * length;
    });
    assert(result.weight == 12);
    assert((result.vertices == std::vector<int>{0, 2, 4, 6}));
}
