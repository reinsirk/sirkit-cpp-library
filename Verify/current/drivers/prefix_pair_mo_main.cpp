// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <algorithm>
#include <cstdint>
#include <vector>

namespace
{
struct Moments
{
    std::int64_t count{}, sum{};

    Moments &operator+=(const Moments &other)
    {
        count += other.count;
        sum += other.sum;
        return *this;
    }

    Moments operator-(const Moments &other) const
    {
        return {count - other.count, sum - other.sum};
    }
};

struct Sequence
{
    std::vector<int> value, rank;
    sirkit::FenwickTree<Moments> tree;
    Moments total;

    void read(int n, std::vector<int> &keys)
    {
        value.resize(n);
        for (auto &v : value)
        {
            verify_in >> v;
            keys.push_back(v);
        }
    }

    void prepare(const std::vector<int> &keys)
    {
        tree.reset(static_cast<int>(keys.size()));
        rank.reserve(value.size());
        for (int v : value)
        {
            rank.push_back(static_cast<int>(std::lower_bound(keys.begin(), keys.end(), v) - keys.begin()));
        }
    }

    std::int64_t change(int i, int sign, Sequence &other)
    {
        const auto v = static_cast<std::int64_t>(value[i]);
        const int r = rank[i];
        const auto lower = other.tree.sum(0, r);
        const Moments delta{sign, sign * v};
        tree.add(r, delta);
        total += delta;
        return sign * ((2 * lower.count - other.total.count) * v + other.total.sum - 2 * lower.sum);
    }
};
}

int main()
{
    int n{};
    verify_in >> n;
    Sequence a, b;
    std::vector<int> keys;
    keys.reserve(2 * n);
    a.read(n, keys);
    b.read(n, keys);
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    a.prepare(keys);
    b.prepare(keys);
    int q{};
    verify_in >> q;
    sirkit::PrefixPairMo mo(n, n);
    mo.reserve_queries(q);
    for (int i = 0; i < q; ++i)
    {
        int x{}, y{};
        verify_in >> x >> y;
        mo.add_query(x, y);
    }
    std::int64_t current = 0;
    std::vector<std::int64_t> answers(q);
    mo.run([&](int i)
           {
               current += a.change(i, 1, b);
           },
           [&](int i)
           {
               current += a.change(i, -1, b);
           },
           [&](int j)
           {
               current += b.change(j, 1, a);
           },
           [&](int j)
           {
               current += b.change(j, -1, a);
           },
           [&](std::size_t id)
           {
               answers[id] = current;
           });
    for (const auto answer : answers)
    {
        verify_out << answer << '\n';
    }
}
