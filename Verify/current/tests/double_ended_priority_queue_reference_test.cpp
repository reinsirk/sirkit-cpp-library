// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Double_Ended_Priority_Queue.cpp"
#include <cassert>
#include <functional>
#include <iterator>
#include <random>
#include <set>
#include <vector>

int main()
{
    // 孫が0～4個の境界を、重複と逆順比較を含めて全列挙する。
    for (int n = 1; n <= 9; ++n)
    {
        int patterns = 1;
        for (int i = 0; i < n; ++i) patterns *= 3;
        for (int mask = 0; mask < patterns; ++mask)
        {
            std::vector<int> input(n);
            int code = mask;
            for (auto &x : input)
            {
                x = code % 3;
                code /= 3;
            }
            sirkit::DoubleEndedPriorityQueue<int, std::greater<int>> heap(input);
            std::multiset<int> sorted(input.begin(), input.end());
            while (!sorted.empty())
            {
                assert(heap.min() == *sorted.rbegin() && heap.max() == *sorted.begin());
                const bool low = sorted.size() % 2 == 0;
                auto it = low ? std::prev(sorted.end()) : sorted.begin();
                assert((low ? heap.pop_min() : heap.pop_max()) == *it);
                sorted.erase(it);
            }
        }
    }

    std::mt19937 random(19094);
    for (int trial = 0; trial < 100; ++trial)
    {
        std::vector<int> values(trial);
        for (auto &item : values)
        {
            item = static_cast<int>(random() % 80) - 40;
        }
        sirkit::DoubleEndedPriorityQueue<int> queue(values);
        std::multiset<int> expected(values.begin(), values.end());
        for (int request = 0; request < 1000; ++request)
        {
            const auto kind = random() % 5;
            if (expected.empty() || kind < 3)
            {
                const auto value = static_cast<int>(random() % 83) - 42;
                queue.push(value);
                expected.insert(value);
            }
            else if (kind == 3)
            {
                assert(queue.pop_min() == *expected.begin());
                expected.erase(expected.begin());
            }
            else
            {
                const auto last = std::prev(expected.end());
                assert(queue.pop_max() == *last);
                expected.erase(last);
            }
            assert(queue.size() == expected.size() && queue.empty() == expected.empty());
            if (!expected.empty())
            {
                assert(queue.min() == *expected.begin() && queue.max() == *expected.rbegin());
            }
        }
        for (auto it = expected.begin(); it != expected.end(); ++it)
        {
            assert(queue.pop_min() == *it);
        }
        assert(queue.empty());
    }
    sirkit::DoubleEndedPriorityQueue<int, std::greater<int>> reverse({1, 2, 1, 3});
    reverse.push(0);
    assert(reverse.pop_min() == 3 && reverse.pop_max() == 0);
#ifndef SKIP_RUNTIME_CHECKS
    const auto invalid = [](auto operation)
    {
        try
        {
            operation();
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    };
    sirkit::DoubleEndedPriorityQueue<int> empty;
    invalid([&]()
            {
                return empty.min();
            });
    invalid([&]()
            {
                return empty.max();
            });
    invalid([&]()
            {
                return empty.pop_min();
            });
    invalid([&]()
            {
                return empty.pop_max();
            });
#endif
}
