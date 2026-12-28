// SPDX-License-Identifier: CC0-1.0
#include "../DataStructure/Dynamic_Interval_Extremum.cpp"
#include <functional>
#include <iostream>

int main()
{
    // 各時間帯で利用できる料金のうち、最も安いものを選ぶ。
    sirkit::DynamicIntervalExtremum<int, std::greater<>> prices(6);
    prices.insert(1, 5, 120);
    const auto sale = prices.insert(3, 6, 90);
    prices.insert(2, 5, 90);
    if (const auto best = prices.query(3))
    {
        std::cout << best->value << ' ' << best->id << '\n'; // 90 1
    }
    prices.erase(sale);
    if (const auto best = prices.query(3))
    {
        std::cout << best->value << ' ' << best->id << '\n'; // 90 2
    }
    if (!prices.query(5))
    {
        std::cout << "none\n";
    }
    std::cout << prices.length() << ' ' << prices.size() << ' ' << prices.active(sale) << '\n'; // 6 2 0
    prices.clear();
    std::cout << prices.empty() << '\n'; // 1

    sirkit::DynamicIntervalExtremum<int> scores(4);
    scores.insert(0, 4, -2);
    scores.insert(1, 3, 5);
    std::cout << scores.query(1)->value << '\n'; // 5
}
