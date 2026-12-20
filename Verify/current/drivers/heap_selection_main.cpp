// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <algorithm>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

int main()
{
    int x{}, y{}, z{}, k{};
    verify_in >> x >> y >> z >> k;
    using Sum = std::int64_t;
    std::vector<Sum> a(x), b(y), c(z), pairs;
    for (auto &v : a) verify_in >> v;
    for (auto &v : b) verify_in >> v;
    for (auto &v : c) verify_in >> v;
    for (auto u : a)
        for (auto v : b) pairs.push_back(u + v);
    std::sort(pairs.begin(), pairs.end(), std::greater<>{});
    std::sort(c.begin(), c.end(), std::greater<>{});
    using Point = std::pair<int, int>;
    auto value = [&](Point p) { return pairs[p.first] + c[p.second]; };
    auto selected = sirkit::heap_select_k(Point{0, 0}, k, [&](Point p, auto emit) {
        auto [i, j] = p;
        if (j + 1 < z) emit(Point{i, j + 1});
        if (j == 0 && i + 1 < x * y) emit(Point{i + 1, 0});
    }, [&](Point p, Point q) { return value(p) > value(q); });
    std::vector<Sum> answers;
    for (auto p : selected) answers.push_back(value(p));
    std::sort(answers.begin(), answers.end(), std::greater<>{});
    for (auto v : answers) verify_out << v << '\n';
}
