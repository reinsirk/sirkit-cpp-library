// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Radix_Heap.cpp"
#include <cassert>
#include <cstdlib>
#include <new>

namespace
{
int remaining = -1;
}

#if defined(__GNUC__) || defined(__clang__)
[[gnu::noinline]]
#endif
void *operator new(std::size_t size)
{
    if (remaining == 0)
    {
        throw std::bad_alloc();
    }
    if (remaining > 0) --remaining;
    if (auto *ptr = std::malloc(size ? size : 1)) return ptr;
    throw std::bad_alloc();
}

void operator delete(void *ptr) noexcept { std::free(ptr); }
void operator delete(void *ptr, std::size_t) noexcept { std::free(ptr); }

int main()
{
    // 再分類中、下位バケットへの追加が一部成功した後でも再試行できる。
    for (int limit = 0; limit < 3; ++limit)
    {
        sirkit::RadixHeap<unsigned, int> heap;
        for (unsigned k : {12u, 9u, 8u, 20u}) heap.emplace(k, static_cast<int>(k));
        remaining = limit;
        try
        {
            (void)heap.pop();
            assert(false);
        }
        catch (const std::bad_alloc &)
        {
            remaining = -1;
        }
        assert(heap.size() == 4 && heap.lower_bound() == 0 && heap.top().first == 8);
        for (int k : {8, 9, 12, 20}) assert(heap.pop().second == k);
        assert(heap.empty());
    }
}
