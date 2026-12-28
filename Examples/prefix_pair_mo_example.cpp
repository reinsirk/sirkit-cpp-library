// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Prefix_Pair_Mo.cpp"

#include <array>
#include <cassert>
#include <cstddef>

int main()
{
    // 2列の接頭辞から1個ずつ選び、値が一致する組を数える。
    constexpr std::array a{1, 2, 1};
    constexpr std::array b{2, 2, 1, 3};
    sirkit::PrefixPairMo mo(3, 4);
    mo.add_query(3, 2);
    mo.add_query(0, 4);
    mo.add_query(2, 3);
    mo.add_query(3, 4);

    std::array<int, 4> ca{}, cb{};
    std::array<int, 4> answers{};
    int pairs = 0;
    auto update_a = [&](int i, int sign)
    {
        const int x = a[i];
        pairs += sign * cb[x];
        ca[x] += sign;
    };
    auto update_b = [&](int j, int sign)
    {
        const int y = b[j];
        pairs += sign * ca[y];
        cb[y] += sign;
    };
    mo.run([&](int i)
           {
               update_a(i, 1);
           },
           [&](int i)
           {
               update_a(i, -1);
           },
           [&](int j)
           {
               update_b(j, 1);
           },
           [&](int j)
           {
               update_b(j, -1);
           },
           [&](std::size_t id)
           {
               answers[id] = pairs;
           });
    assert((answers == std::array{2, 0, 3, 4}));
}
