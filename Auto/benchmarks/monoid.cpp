// SPDX-License-Identifier: CC0-1.0
#include "sirkit/synthesis/monoid.hpp"
#include "DataStructure/Segment_Tree.cpp"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <random>
#include <utility>
#include <vector>

using Int = std::int64_t;
using Monoid = sirkit::synthesis::IntervalMonoid<sirkit::synthesis::IntervalMonoidKind::max_subarray_with_empty>;
using Clock = std::chrono::steady_clock;

int main()
{
    constexpr int n = 1 << 16;
    constexpr std::size_t q = 8192;
    std::mt19937 generator(96389);
    struct Query { int left, right; Int value; bool set; };
    std::vector<Int> values(n);
    std::vector<Query> queries(q);
    for (auto& x : values) x = static_cast<Int>(generator() % 201) - 100;
    for (std::size_t i = 0; i < queries.size(); ++i) {
        const auto a = static_cast<int>(generator() % n);
        const auto b = static_cast<int>(generator() % n);
        if (i % 4 == 0) queries[i] = {a, a, static_cast<Int>(generator() % 201) - 100, true};
        else queries[i] = {std::min(a, b), std::max(a, b) + 1, 0, false};
    }

    const auto scan = [&] {
        auto live = values;
        std::vector<Int> output;
        output.reserve(q);
        const auto start = Clock::now();
        for (const auto& [l, r, v, update] : queries) {
            if (update) live[l] = v;
            else {
                Int best = 0, suffix = 0;
                for (int i = l; i < r; ++i) {
                    suffix = std::max<Int>(0, suffix + live[i]);
                    best = std::max(best, suffix);
                }
                output.push_back(best);
            }
        }
        const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
        return std::pair(ns, std::move(output));
    };
    const auto tree = [&] {
        std::vector<Monoid::Node> leaves;
        leaves.reserve(values.size());
        for (const auto v : values) leaves.push_back(Monoid::lift(v));
        sirkit::SegmentTree<Monoid::Node, Monoid::op, Monoid::e> segment(leaves);
        std::vector<Int> output;
        output.reserve(q);
        const auto start = Clock::now();
        for (const auto& [l, r, v, update] : queries) {
            if (update) segment.set(l, Monoid::lift(v));
            else output.push_back(Monoid::extract(segment.prod(l, r)).value());
        }
        const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count();
        return std::pair(ns, std::move(output));
    };
    std::vector<Int> scan_times, tree_times;
    for (int iteration = -1; iteration < 9; ++iteration) {
        const auto first = (iteration % 2 == 0) ? scan() : tree();
        const auto second = (iteration % 2 == 0) ? tree() : scan();
        if (first.second != second.second) std::abort();
        if (iteration < 0) continue;
        scan_times.push_back(iteration % 2 == 0 ? first.first : second.first);
        tree_times.push_back(iteration % 2 == 0 ? second.first : first.first);
    }
    std::ranges::sort(scan_times);
    std::ranges::sort(tree_times);
    std::cout << "kadane_ns=" << scan_times[4] << " tree_ns=" << tree_times[4] << '\n';
}
