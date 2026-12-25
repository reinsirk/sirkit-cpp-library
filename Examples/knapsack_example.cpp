// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Knapsack.cpp"
#include <cassert>
#include <vector>

int main()
{
    const std::vector<sirkit::KnapsackItem> items{{2, 3, 3}, {5, 8}};
    assert(sirkit::maximize_knapsack(7, items) == 11);
    assert(!sirkit::maximize_exact_knapsack(3, items));

    const std::vector<sirkit::KnapsackByValue::Item> by_value{{3, 4}, {5, 9}, {4, 7}};
    const sirkit::KnapsackByValue table(by_value);
    assert(table.max_value(8) == 13);
    assert(table.minimum_weight(11) == 7);

    const std::vector<sirkit::SparseKnapsack::Item> sparse_items{{3, 4}, {5, 9}, {4, 7}};
    const sirkit::SparseKnapsack sparse(8, sparse_items);
    assert(sparse.max_value() == table.max_value(8));
    assert(sparse.max_value(4) == 7);
}
