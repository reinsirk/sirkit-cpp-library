// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Grouped_Isotonic_Regression.cpp"
#include <iostream>
#include <vector>

int main()
{
    using Model = sirkit::GroupedIsotonicL1;
    const Model model({{9, 7, 8}, {0, 2}, {4}});
    const std::vector<Model::Term> order{{0, -3}, {1}, {2}};
    const auto fit = model.fit(order);
    std::cout << fit.cost << '\n'; // 9
    for (auto v : fit.values)
    {
        std::cout << v << ' '; // 4 4 4
    }
    std::cout << '\n';

    // 組1の観測値を、そのままの位置と3だけずらした位置で使う。
    const std::vector<Model::Term> other{{1}, {1, 3}, {0}};
    std::cout << model.minimum_cost(other) << '\n'; // 6
}
