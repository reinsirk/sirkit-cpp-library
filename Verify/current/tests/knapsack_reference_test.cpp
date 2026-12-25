// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Knapsack.cpp"
#include <cassert>
#include <random>

namespace
{
std::vector<std::int64_t> exhaustive(std::size_t capacity, const std::vector<sirkit::KnapsackItem> &items)
{
    std::vector<std::int64_t> answer(capacity + 1, -1);
    const auto search = [&](auto &&self, std::size_t item, std::size_t weight, std::int64_t value) -> void
    {
        if (item == items.size())
        {
            answer[weight] = std::max(answer[weight], value);
            return;
        }
        const auto current = items[item];
        for (std::size_t count = 0; count <= current.count; ++count)
        {
            const auto total_weight = weight + count * current.weight;
            if (total_weight > capacity)
            {
                break;
            }
            self(self, item + 1, total_weight, value + static_cast<std::int64_t>(count) * current.value);
        }
    };
    search(search, 0, 0, 0);
    return answer;
}

void check_expanded_items()
{
    const std::vector<sirkit::KnapsackItem> items{{3, 8, 2}, {4, 7}, {6, 17}, {2, 5}};
    std::vector<sirkit::KnapsackByValue::Item> value_items;
    std::vector<sirkit::SparseKnapsack::Item> sparse_items;
    for (const auto &[weight, value, count] : items)
    {
        value_items.insert(value_items.end(), count, {weight, static_cast<std::size_t>(value)});
        sparse_items.insert(sparse_items.end(), count, {weight, static_cast<std::uint64_t>(value)});
    }
    constexpr std::size_t kCapacity = 14;
    const sirkit::KnapsackByValue by_value(value_items);
    const sirkit::SparseKnapsack sparse(kCapacity, sparse_items);
    const auto exact = exhaustive(kCapacity, items);
    std::int64_t best = 0;
    for (std::size_t budget = 0; budget <= kCapacity; ++budget)
    {
        best = std::max(best, exact[budget]);
        assert(sirkit::maximize_knapsack(budget, items) == best);
        assert(by_value.max_value(budget) == static_cast<std::size_t>(best));
        assert(sparse.max_value(budget) == static_cast<std::uint64_t>(best));
    }
    assert(by_value.minimum_weight(7) == 4 && by_value.max_value(4) == 8);
}

template <class Exception, class Operation>
void expect_error(Operation run)
{
    try
    {
        run();
        assert(false);
    }
    catch (const Exception &)
    {
    }
}
}

int main()
{
    using sirkit::KnapsackItem;
    using sirkit::maximize_exact_knapsack;
    using sirkit::maximize_knapsack;
    check_expanded_items();
    std::mt19937 random(1157);
    assert(maximize_knapsack(0, {}) == 0);
    assert(maximize_exact_knapsack(1, {}) == std::nullopt);
    for (unsigned trial = 0; trial < 2500; ++trial)
    {
        const auto capacity = random() % 40;
        std::vector<KnapsackItem> items(random() % 8);
        for (auto &item : items)
        {
            item = {random() % 11, static_cast<std::int64_t>(random() % 13), random() % 5};
        }
        const auto expected = exhaustive(capacity, items);
        assert(maximize_knapsack(capacity, items) == *std::max_element(expected.begin(), expected.end()));
        const auto exact = maximize_exact_knapsack(capacity, items);
        assert(exact.value_or(-1) == expected.back());
    }
    const std::vector<KnapsackItem> max_case(100, {1, 10'000, 100'000});
    for (const auto capacity : {30'000U, 100'000U})
    {
        assert(maximize_exact_knapsack(capacity, max_case) == 10'000LL * capacity);
    }
    const auto inf = std::numeric_limits<std::int64_t>::max();
    assert(maximize_knapsack(0, std::vector<KnapsackItem>{{0, inf}}) == inf);
    assert(maximize_knapsack(1, std::vector<KnapsackItem>{{1, inf}, {1, 1}}) == inf);
    assert(maximize_exact_knapsack(4, std::vector<KnapsackItem>{{2, 0, 2}}) == 0);
    expect_error<std::overflow_error>([&]
                                      {
                                          maximize_knapsack(2, std::vector<KnapsackItem>{{1, inf, 2}});
                                      });
    expect_error<std::overflow_error>([&]
                                      {
                                          maximize_knapsack(0, std::vector<KnapsackItem>{{0, inf, 2}});
                                      });
    expect_error<std::overflow_error>([&]
                                      {
                                          maximize_exact_knapsack(2, std::vector<KnapsackItem>{{0, inf}, {1, 1}});
                                      });
    expect_error<std::overflow_error>([&]
                                      {
                                          maximize_exact_knapsack(2, std::vector<KnapsackItem>{{0, inf}, {1, 1}, {2, 0}});
                                      });
    expect_error<std::length_error>([&]
                                    {
                                        maximize_knapsack(std::numeric_limits<std::size_t>::max(), {});
                                    });
#ifndef SKIP_RUNTIME_CHECKS
    expect_error<std::invalid_argument>([&]
                                        {
                                            maximize_knapsack(3, std::vector<KnapsackItem>{{2, -1}});
                                        });
#endif
}
