// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Small_Sort.cpp"
#include <array>
#include <cassert>
#include <vector>

int main()
{
    std::vector<std::int32_t> values(200000);
    for (int i = 0; i < 200000; ++i) values[i] = (i * 7919) % 200000;
    sirkit::sort_int32(values);
    assert(std::is_sorted(values.begin(), values.end()));

    std::array<std::int32_t, 10> a{9, -4, 7, 3, 0, 3, 5, 1, 2, -1};
    sirkit::small_sort(a);
    assert((a == std::array<std::int32_t, 10>{-4, -1, 0, 1, 2, 3, 3, 5, 7, 9}));

    std::vector<std::int32_t> b{5, 4, 3, 2, 1};
    sirkit::small_sort(std::span(b).subspan(1, 3));
    assert((b == std::vector<std::int32_t>{5, 2, 3, 4, 1}));
}
