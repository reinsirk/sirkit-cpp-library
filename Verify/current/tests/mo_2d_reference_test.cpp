// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Mo_2D.cpp"
#include <cassert>
#include <climits>
#include <cstdlib>

using sirkit::Mo2D;
using Rect = Mo2D::Query;

bool contains(Rect q, int i, int j)
{
    return q.top <= i && i < q.bottom && q.left <= j && j < q.right;
}

void check(const Mo2D &mo, int row_width, int col_width)
{
    const auto order = mo.order(row_width, col_width);
    auto ids = order;
    std::sort(ids.begin(), ids.end());
    assert(ids.size() == mo.query_count());
    for (std::size_t i = 0; i < ids.size(); ++i) assert(ids[i] == i);
    std::vector<int> active(mo.rows() * mo.cols());
    std::size_t index = 0;
    Rect before{};
    auto update = [&](int i, int j, bool adding) {
        assert(0 <= i && i < mo.rows() && 0 <= j && j < mo.cols());
        assert(contains(before, i, j) != adding);
        assert(contains(mo.query(order.at(index)), i, j) == adding);
        int &bit = active.at(i * mo.cols() + j);
        assert(bit != adding);
        bit = adding;
    };
    const auto last = mo.run(
        [&](int i, int j) { update(i, j, true); },
        [&](int i, int j) { update(i, j, false); },
        [&](std::size_t id) {
            assert(id == order.at(index));
            ++index;
            before = mo.query(id);
            for (int i = 0; i < mo.rows(); ++i)
                for (int j = 0; j < mo.cols(); ++j)
                    assert(active[i * mo.cols() + j] == contains(before, i, j));
        }, row_width, col_width);
    assert(index == ids.size() && before == last);
}

template<class Error, class Action>
void rejects(Action action)
{
    try { action(); }
    catch (const Error &) { return; }
    std::abort();
}

int main()
{
    for (int h = 0; h <= 5; ++h)
        for (int w = 0; w <= 5; ++w)
        {
            Mo2D mo(h, w);
            assert(mo.rows() == h && mo.cols() == w && mo.empty());
            check(mo, 0, 0);
            mo.reserve_queries(64);
            for (int t = 0; t <= h; ++t)
                for (int l = 0; l <= w; ++l)
                    for (int b = t; b <= h; ++b)
                        for (int r = l; r <= w; ++r)
                        {
                            const auto id = mo.add_query(t, l, b, r);
                            assert(id + 1 == mo.query_count());
                            assert((mo.queries()[id] == Rect{t, l, b, r}));
                        }
            mo.add_query(0, 0, h, w);
            for (int row : {0, 1, 3, INT_MAX})
                for (int col : {0, 1, 2, INT_MAX}) check(mo, row, col);
            auto copy = mo;
            mo.clear_requests();
            assert(!copy.empty() && mo.empty());
            const auto first = mo.add_query(0, 0, h, w);
            const auto second = mo.add_query(0, 0, h, w);
            assert(first == 0 && second == 1 && mo.order()[0] == 0);
            check(mo, 0, 0);
        }

    Mo2D big(INT_MAX, INT_MAX);
    big.add_query(0, 0, INT_MAX, 0);
    big.add_query(INT_MAX - 1, INT_MAX - 1, INT_MAX, INT_MAX);
    int adds = 0;
    big.run([&](int i, int j) { ++adds; assert(i == INT_MAX - 1 && j == INT_MAX - 1); },
            [](int, int) {}, [](std::size_t) {});
    assert(adds == 1);
    Mo2D m(2, 3);
    m.add_query(0, 0, 1, 1);
    rejects<int>([&] { m.run([](int, int) { throw 1; }, [](int, int) {}, [](std::size_t) {}); });
#ifndef SKIP_RUNTIME_CHECKS
    rejects<std::invalid_argument>([] { Mo2D bad(-1, 0); });
    rejects<std::invalid_argument>([] { Mo2D bad(0, -1); });
    rejects<std::invalid_argument>([&] { m.order(-1, 0); });
    rejects<std::invalid_argument>([&] { m.order(0, -1); });
    rejects<std::out_of_range>([&] { m.query(1); });
    for (auto q : {Rect{-1,0,1,1}, Rect{1,0,0,1}, Rect{0,0,3,1}, Rect{0,-1,1,1},
                   Rect{0,2,1,1}, Rect{0,0,1,4}})
        rejects<std::out_of_range>([&] { m.add_query(q.top, q.left, q.bottom, q.right); });
#endif
    assert(m.query_count() == 1);
    check(m, 0, 0);
}
