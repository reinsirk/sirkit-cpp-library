// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Top_K_Sum.cpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <functional>
#include <limits>
#include <numeric>
#include <optional>
#include <random>
#include <type_traits>
#include <utility>
#include <vector>

template <bool Largest>
void Check()
{
    using Values = sirkit::TopKSum<int, Largest, std::int64_t>;
    Values values;
    std::vector<int> reference;
    std::size_t k = 0;
    std::mt19937 rng(984215);
    for (int index = 0; index < 5000; ++index)
    {
        const int value = static_cast<int>(rng() % 41) - 20;
        switch (rng() % 5)
        {
        case 0:
        case 1:
            values.insert(value);
            reference.push_back(value);
            break;
        case 2:
        {
            const auto found = std::find(reference.begin(), reference.end(), value);
            assert(values.erase(value) == (found != reference.end()));
            if (found != reference.end())
            {
                reference.erase(found);
            }
            break;
        }
        case 3:
            k = rng() % 75;
            values.set_k(k);
            break;
        default:
            if (rng() % 7 == 0)
            {
                values.clear();
                reference.clear();
            }
            break;
        }
        std::sort(reference.begin(), reference.end());
        if constexpr (Largest)
        {
            std::reverse(reference.begin(), reference.end());
        }
        const std::size_t count = std::min(k, reference.size());
        assert(values.size() == reference.size() && values.empty() == reference.empty() && values.k() == k);
        assert(values.sum() == std::accumulate(reference.begin(), reference.begin() + static_cast<std::ptrdiff_t>(count),
                                               std::int64_t{0}));
        const std::optional<int> kth = k == 0 || reference.size() < k ? std::nullopt : std::optional(reference[k - 1]);
        assert(values.kth() == kth);
    }
    Values copied = values;
    Values moved = std::move(values);
    assert(values.empty() && values.k() == 0 && values.sum() == 0);
    values = std::move(copied);
    assert(values.sum() == moved.sum() && values.k() == k && values.kth() == moved.kth());
}

template <bool Largest>
void CheckBlocks()
{
    using Values = sirkit::TopKSum<int, Largest, std::int64_t>;
    using Order = std::conditional_t<Largest, std::greater<int>, std::less<int>>;
    Values values;
    std::vector<int> reference;
    std::size_t k = 0;
    const auto check = [&](const Values &v)
    {
        assert(v.k() == k && v.size() == reference.size() && v.empty() == reference.empty());
        const auto end = reference.begin() + static_cast<std::ptrdiff_t>(std::min(k, reference.size()));
        assert(v.sum() == std::accumulate(reference.begin(), end, std::int64_t{0}));
        const auto expected = !k || k > reference.size() ? std::nullopt : std::optional(reference[k - 1]);
        assert(v.kth() == expected);
    };
    const auto add = [&](int x)
    {
        values.insert(x);
        reference.insert(std::lower_bound(reference.begin(), reference.end(), x, Order{}), x);
        check(values);
    };
    const auto remove = [&](int x)
    {
        const auto found = std::find(reference.begin(), reference.end(), x);
        assert(values.erase(x) == (found != reference.end()));
        if (found != reference.end())
        {
            reference.erase(found);
        }
        check(values);
    };
    const auto select = [&](std::size_t count)
    {
        values.set_k(count);
        k = count;
        check(values);
    };
    const auto clear = [&]
    {
        values.clear();
        reference.clear();
        check(values);
    };

    add(-7);
    select(1);
    check(Values(values));
    remove(-8);
    remove(-7);

    // 先頭か末尾のブロックだけを空にし、以前の最小値を下回る値を追加する。
    select(std::numeric_limits<std::size_t>::max());
    for (int i = 0; i < 96; ++i)
    {
        add(i);
    }
    remove(32);
    remove(32);
    add(32);
    for (int i = 0; i < 32; ++i)
    {
        remove(i);
    }
    for (int i = 1; i <= 128; ++i)
    {
        add(-i);
    }
    for (const unsigned count : {0u, 1u, 31u, 32u, 33u, 64u, 129u, 192u, 193u, 95u})
    {
        select(count);
        check(Values(values));
    }
    Values copy = values;
    Values single(1);
    single.insert(999);
    values.swap(single);
    check(single);
    assert(values.size() == 1 && values.sum() == 999);
    values = std::move(single);
    check(values);
    single = copy;
    check(single);
    clear();
    check(Values(values));
    assert(copy.size() == 192 && single.size() == 192);

    // 分割時の下限と同じ値が直前のブロックだけに残る場合。
    select(0);
    for (int i = 0; i < 64; ++i)
    {
        add(0);
    }
    for (int i = 1; i <= 32; ++i)
    {
        add(Largest ? -i : i);
    }
    for (int i = 0; i <= 64; ++i)
    {
        remove(0);
    }

    // 重複、存在しない値の削除、境界の往復を組み合わせる。
    std::mt19937 rng(708631);
    for (int i = 0; i < 640; ++i)
    {
        add(static_cast<int>(rng() % 61) - 30);
    }
    for (int i = 0; i < 3200; ++i)
    {
        select(rng() % (reference.size() + 2));
        remove(reference[rng() % reference.size()]);
        add(static_cast<int>(rng() % 61) - 30);
        remove(100);
    }
    select(reference.size());
    while (!reference.empty())
    {
        remove(reference.back());
    }
    add(123);
    remove(123);
}

void CheckPartialSums()
{
    // 各ブロックの和がSumに収まらなくても、選んだ全体の和は表せる。
    sirkit::TopKSum<int, true, std::int8_t> narrow(256);
    sirkit::TopKSum<std::int64_t> wide(256);
    constexpr auto high = std::numeric_limits<std::int64_t>::max();
    constexpr auto low = std::numeric_limits<std::int64_t>::lowest();
    for (int i = 1; i <= 96; ++i)
    {
        narrow.insert(127);
        narrow.insert(-127);
        assert(narrow.sum() == 0);
        wide.insert(high);
        wide.insert(low);
        assert(wide.sum() == -i);
    }
    narrow.set_k(191);
    assert(narrow.sum() == 127 && narrow.kth() == -127);
    wide.set_k(0);
    wide.set_k(192);
    assert(wide.sum() == -96 && wide.kth() == high);
}

int main()
{
    Check<false>();
    Check<true>();
    CheckBlocks<false>();
    CheckBlocks<true>();
    CheckPartialSums();
    sirkit::TopKSum<std::int64_t> values(2);
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
    values.insert(kMax);
    values.insert(0);
    values.insert(kMin);
    assert(values.sum() == kMin && values.kth() == 0);
    assert(values.erase(0) && values.sum() == -1 && values.kth() == kMax);
    values.set_k(std::numeric_limits<std::size_t>::max());
    assert(values.sum() == -1 && !values.kth());
    values.set_k(0);
    assert(values.sum() == 0 && !values.kth());
}
