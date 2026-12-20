#include "../Algorithm/Heap_Selection.cpp"
#include <algorithm>
#include <cassert>
#include <vector>

int main()
{
    const std::vector<int> heap{1, 3, 2, 9, 4};
    auto ids = sirkit::heap_select_indices(heap, 3);
    std::sort(ids.begin(), ids.end());
    assert((ids == std::vector<std::size_t>{0, 1, 2}));
}
