// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Dynamic_LIS.cpp"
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
using Sequence = sirkit::DynamicLIS<int>;

template <class Operation>
void try_failures(const Sequence &initial, Operation run, const std::vector<int> &expected,
                  std::size_t length, bool copying = false)
{
    const auto original = initial.values();
    const auto original_length = initial.length();
    const int live = outstanding;
    // Each replay has the same initial state. Advance the failing allocation until the first success.
    for (int budget = 0;; ++budget)
    {
        bool done = false;
        {
            auto seq = initial;
            remaining = budget;
            try
            {
                run(seq);
                remaining = -1;
                assert(seq.values() == expected && seq.length() == length);
                done = true;
            }
            catch (const std::bad_alloc &)
            {
                remaining = -1;
                if (copying)
                {
                    assert(seq.values() == original && seq.length() == original_length);
                    assert(seq.capacity() == initial.capacity());
                }
                else
                {
                    assert(seq.capacity() == 0 && seq.empty() && seq.size() == 0);
                    assert(seq.length() == 0 && seq.values().empty());
                }
                // Reassign the object after the exception and retry the very same edit.
                seq = initial;
                run(seq);
                assert(seq.values() == expected && seq.length() == length);
            }
            assert(initial.values() == original && initial.length() == original_length);
        }
        assert(outstanding == live);
        if (done)
        {
            break;
        }
    }
}
}

int main()
{
    std::vector<int> increasing;
    for (int i = 0; i < 63; ++i)
    {
        increasing.push_back(i);
    }
    const Sequence source(increasing, 64);
    std::vector<int> expected{0, 1, 2, -1};
    for (int i = 3; i < 63; ++i)
    {
        expected.push_back(i);
    }
    try_failures(
        source,
        [](auto &s)
        {
            s.insert(3, -1);
        },
        expected, 63);
    expected = increasing;
    expected.erase(expected.begin() + 3);
    try_failures(
        source,
        [](auto &s)
        {
            s.erase(3);
        },
        expected, 62);
    expected = increasing;
    expected[3] = -1;
    try_failures(
        source,
        [](auto &s)
        {
            s.set(3, -1);
        },
        expected, 62);
    const Sequence one(std::vector<int>{99}, 4);
    try_failures(
        one,
        [&source](auto &s)
        {
            s = source;
        },
        increasing, 63, true);
}
