// SPDX-License-Identifier: CC0-1.0
#include "../DataStructure/Rollback_Lazy_Segment_Tree.cpp"

#include <array>
#include <cassert>
#include <cstddef>

long long Combine(long long a, long long b)
{
    return a + b;
}

long long Zero()
{
    return 0;
}

long long AddToSum(long long add, long long sum, std::size_t length)
{
    return sum + add * static_cast<long long>(length);
}

bool AtMostEight(long long sum)
{
    return sum <= 8;
}

int main()
{
    using Tree = sirkit::RollbackLazySegmentTree<long long, long long, Combine, Zero, AddToSum, Combine>;
    const std::array<long long, 4> values{1, 2, 3, 4};
    Tree tree(values);

    // 区間加算を試す。
    const auto before = tree.snapshot();
    tree.apply(1, 4, 5); // 1, 7, 8, 9
    assert(tree.all_prod() == 25);
    [[maybe_unused]] const auto after = tree.snapshot();
    assert(tree.max_right<AtMostEight>(0) == 2);
    assert(tree.min_left(4, [](long long s) { return s <= 17; }) == 2);
    assert(after == tree.snapshot());

    // 同じ配列から別の更新を試し、こちらを残す。
    tree.rollback(before);
    tree.apply(2, 6); // 1, 2, 9, 4
    tree.clear_history();
    assert(tree.prod(0, 3) == 12);

    const auto saved = tree.snapshot();
    tree.set(2, 0);
    assert(tree.get(2) == 0);
    tree.rollback(saved);
    assert(tree.get(2) == 9);
}
