// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Capped_Range_LIS.cpp"
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <new>
#include <vector>

namespace
{
std::atomic<int> remaining{-1};
std::atomic<int> outstanding{0};
}

[[gnu::noinline]] void *operator new(std::size_t n)
{
    if (remaining == 0)
    {
        throw std::bad_alloc();
    }
    if (remaining > 0)
    {
        --remaining;
    }
    auto *p = std::malloc(n == 0 ? 1 : n);
    if (!p)
    {
        throw std::bad_alloc();
    }
    ++outstanding;
    return p;
}
void *operator new[](std::size_t n)
{
    return ::operator new(n);
}
[[gnu::noinline]] void operator delete(void *p) noexcept
{
    if (p)
    {
        --outstanding;
        std::free(p);
    }
}
void operator delete[](void *p) noexcept
{
    ::operator delete(p);
}
void operator delete(void *p, std::size_t) noexcept
{
    ::operator delete(p);
}
void operator delete[](void *p, std::size_t) noexcept
{
    ::operator delete(p);
}

namespace
{
// 先頭を末尾より大きくし、葉から根まで更新させる。失敗時は割り当て済み領域も解放する。
void check_failures(bool copy)
{
    std::vector<int> a(97);
    std::iota(a.begin(), a.end(), 0);
    const sirkit::CappedRangeLIS source(a, 97);
    const int initial = outstanding;
    for (int budget = 0;; ++budget)
    {
        bool done = false;
        {
            sirkit::CappedRangeLIS target(copy ? std::vector{4} : a, 97);
            remaining = budget;
            try
            {
                if (copy)
                {
                    target = source;
                }
                else
                {
                    target.set(0, 101);
                }
                remaining = -1;
                assert(target.length() == (copy ? 97 : 96));
                done = true;
            }
            catch (const std::bad_alloc &)
            {
                remaining = -1;
                if (copy)
                {
                    assert(target.length() == 1 && target.get(0) == 4);
                }
                else
                {
                    assert(target.empty() && target.values().empty() && target.limit() == 0 && target.length() == 0);
                }
            }
            assert(source.length() == 97);
        }
        assert(outstanding == initial);
        if (done)
        {
            return;
        }
    }
}
} // namespace
int main()
{
    check_failures(false);
    check_failures(true);
}
