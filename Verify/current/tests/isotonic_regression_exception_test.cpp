// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Isotonic_Regression.cpp"

#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <new>

namespace
{
bool reject_allocation = false;
}

[[gnu::noinline]] void *operator new(std::size_t size)
{
    if (!reject_allocation)
    {
        if (auto *p = std::malloc(size ? size : 1))
        {
            return p;
        }
    }
    throw std::bad_alloc();
}

[[gnu::noinline]] void operator delete(void *p) noexcept
{
    std::free(p);
}

void operator delete(void *p, std::size_t) noexcept
{
    ::operator delete(p);
}

namespace
{
using Order = sirkit::IsotonicOrder;

template <class Fit>
void check(Order initial, Order other, int sign)
{
    Fit dst(initial), src(other);
    src.push(2 * sign);
    reject_allocation = true;
    try
    {
        dst = src;
        assert(false);
    }
    catch (const std::bad_alloc &)
    {
        reject_allocation = false;
    }
    assert(dst.empty() && src.size() == 1);
    // コピー失敗後にも元の向きで並んだ2点を別々のブロックに保つ。
    dst.push(0);
    dst.push(2 * sign);
    assert(dst.blocks().size() == 2);
    assert(dst.blocks()[0].mean() == 0 && dst.blocks()[1].mean() == 2 * sign);

    // 確保済みの領域に収まる代入には新たな確保が要らず、成功時は向きも変わる。
    reject_allocation = true;
    dst = src;
    reject_allocation = false;
    dst.push(0);
    assert(dst.blocks().size() == 2);
    assert(dst.blocks()[0].mean() == 2 * sign && dst.blocks()[1].mean() == 0);
    assert(src.size() == 1 && src.blocks()[0].mean() == 2 * sign);
}
} // namespace

int main()
{
    check<sirkit::IntegerPAVA>(Order::nondecreasing, Order::nonincreasing, 1);
    check<sirkit::IntegerPAVA>(Order::nonincreasing, Order::nondecreasing, -1);
    check<sirkit::PAVA>(Order::nondecreasing, Order::nonincreasing, 1);
    check<sirkit::PAVA>(Order::nonincreasing, Order::nondecreasing, -1);
}
