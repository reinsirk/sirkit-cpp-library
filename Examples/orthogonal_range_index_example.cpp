// SPDX-License-Identifier: CC0-1.0
#include "../DataStructure/Orthogonal_Range_Index.cpp"
#include <cassert>
#include <iostream>
#include <vector>

int main()
{
    using Index = sirkit::OrthogonalRangeIndex;
    const std::vector<Index::Point> points{{5, 0}, {1, 2}, {1, 0}, {-3, 0}, {1, 0}};
    const Index index(points);
    const Index::Box box{1, 5, 0, 1};
    assert(index.count(box) == 3);
    assert(index.kth_x(box, 0) == 2);
    assert(index.kth_x(box, 1) == 4);
    assert(!index.kth_x(box, 3));
    std::cout << *index.kth_linf_distance({0, 0}, 2) << '\n';
}
