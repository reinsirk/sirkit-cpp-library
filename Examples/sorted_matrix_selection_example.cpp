// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Sorted_Matrix_Selection.cpp"
#include <array>
#include <cassert>
#include <cstdint>
#include <functional>

int main()
{
    const std::array<int, 3> a{2, 3, 5};
    const std::array<int, 4> b{1, 2, 3, 4};
    auto product = [&](std::size_t i, std::size_t j) { return std::int64_t(a[i]) * b[j]; };

    // 2, 3, 4, 5, 6, 6, 8, 9, 10, 12, 15, 20
    const auto fifth = sirkit::sorted_matrix_select(a.size(), b.size(), 4, product);
    assert(fifth == 6);
    const auto [first, last] = sirkit::sorted_matrix_equal_range(a.size(), b.size(), *fifth, product);
    assert(first == 4 && last == 6);
    assert(!sirkit::sorted_matrix_select(a.size(), b.size(), 12, product));

    const int descending[][3] = {{9, 8, 2}, {6, 4, 2}};
    auto cell = [&](std::size_t i, std::size_t j) { return descending[i][j]; };
    assert(sirkit::sorted_matrix_select(2, 3, 2, cell, std::greater<>{}) == 6);
    const auto [l, r] = sirkit::sorted_matrix_equal_range(2, 3, 7, cell, std::greater<>{});
    assert(l == 2 && r == 2);
}
