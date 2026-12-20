// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Heap_Selection.cpp"
#include <cassert>
#include <random>

int main()
{
    std::mt19937 rng(7);
    for (int n : {0, 1, 2, 3, 4, 9, 50, 99, 250, 2000, 50000})
    for (int mode = 0; mode < 5; ++mode)
    {
        std::vector<int> heap(n);
        for (int i = 0; i < n; ++i)
            heap[i] = mode == 0 ? i : mode == 1 ? 1 : mode == 2 ? rng() % 7 : int(rng());
        std::make_heap(heap.begin(), heap.end(), std::greater<>{});
        auto sorted = heap;
        std::sort(sorted.begin(), sorted.end());
        for (int k : {0, 1, 2, n / 10, n / 2, n - n / 10, n, n + 3})
        {
            auto ids = sirkit::heap_select_indices(heap, k);
            assert(ids.size() == std::size_t(std::min(n, k)));
            std::sort(ids.begin(), ids.end());
            assert(std::adjacent_find(ids.begin(), ids.end()) == ids.end());
            std::vector<int> got;
            for (auto id : ids) got.push_back(heap.at(id));
            std::sort(got.begin(), got.end());
            assert(std::equal(got.begin(), got.end(), sorted.begin()));
        }
    }
    int calls = 0;
    auto result = sirkit::heap_select_k(0, 10000, [&](int i, auto emit) {
        ++calls;
        emit(i * 2 + 1);
        emit(i * 2 + 2);
    });
    assert(calls < 20000);
    std::sort(result.begin(), result.end());
    for (int i = 0; i < 10000; ++i) assert(result.at(i) == i);
#ifndef SKIP_RUNTIME_CHECKS
    for (int test : {0, 1})
    {
        try
        {
            sirkit::heap_select_k(0, 2, [&](int, auto emit) {
                emit(test ? -1 : 1);
                emit(2);
                emit(3);
            });
            assert(false);
        }
        catch (const std::invalid_argument &) {}
    }
#endif
}
