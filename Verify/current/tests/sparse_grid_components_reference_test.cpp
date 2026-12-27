// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_SPARSE_GRID_COMPONENTS_DEFINED
#include "../../../Graph/Sparse_Grid_Components.cpp"
#endif
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Grid = sirkit::SparseGridComponents;
using Cell = Grid::Cell;
using Area = std::int64_t;

void check(int h, int w, const std::vector<Cell> &walls, bool diagonal)
{
    const Grid grid(h, w, walls, diagonal);
    assert(grid.height() == h && grid.width() == w);
    // 障害物は-1、未訪問のマスは-2。マスを1個ずつたどる。
    std::vector<int> ids(h * w, -2);
    for (auto [r, c] : walls)
    {
        ids[r * w + c] = -1;
    }
    int count = 0;
    for (int p = 0; p < h * w; ++p)
    {
        if (ids[p] != -2)
        {
            continue;
        }
        std::vector<int> queue{p};
        ids[p] = count;
        for (std::size_t i = 0; i < queue.size(); ++i)
        {
            const int r = queue[i] / w, c = queue[i] % w;
            for (int dr = -1; dr <= 1; ++dr)
            {
                for (int dc = -1; dc <= 1; ++dc)
                {
                    if (!diagonal && dr * dc != 0)
                    {
                        continue;
                    }
                    const int y = r + dr, x = c + dc;
                    if (y < 0 || x < 0 || y >= h || x >= w)
                    {
                        continue;
                    }
                    const int q = y * w + x;
                    if (ids[q] == -2)
                    {
                        ids[q] = count;
                        queue.push_back(q);
                    }
                }
            }
        }
        assert(grid.component_size(count) == static_cast<Area>(queue.size()));
        ++count;
    }
    assert(grid.component_count() == count);
    for (int p = 0; p < h * w; ++p)
    {
        assert(grid.component(p / w, p % w) == ids[p]);
        const int q = h * w - 1 - p;
        assert(grid.same(p / w, p % w, q / w, q % w) == (ids[p] >= 0 && ids[p] == ids[q]));
    }
}

template <class Error, class Fn>
void throws(Fn fn)
{
    try
    {
        fn();
        assert(false);
    }
    catch (const Error &)
    {
    }
}
void edges()
{
    const int m = std::numeric_limits<int>::max();
    const Area square = Area{m} * m;
    const std::vector<Cell> walls{{m - 1, m - 2}, {m - 2, m - 1}, {m - 1, m - 2}};
    Grid a(m, m, walls), b(m, m, walls, true);
    assert(a.component_count() == 2 && a.component_size(0) == square - 3 && a.component_size(1) == 1);
    assert(!a.same(0, 0, m - 1, m - 1) && b.same(0, 0, m - 1, m - 1));
    assert(b.component_count() == 1 && b.component_size(0) == square - 2);
    Grid c;
    c = a;
    auto d(std::move(a));
    assert(a.height() == 0 && a.width() == 0 && a.component_count() == 0);
    swap(d, b);
    b = std::move(c);
    assert(c.component_count() == 0 && b.component_count() == 2);
    assert(b.component(m - 1, m - 1) == 1);
    auto *alias = &d;
    d = std::move(*alias);
    assert(d.component_count() == 1 && d.component_size(0) == square - 2);
    const auto cap = static_cast<std::size_t>((m - 1) / 3);
    sirkit::detail::check_sparse_grid_count(cap);
    throws<std::length_error>([&]
                              {
                                  sirkit::detail::check_sparse_grid_count(cap + 1);
                              });
#ifndef SKIP_RUNTIME_CHECKS
    throws<std::invalid_argument>([]
                                  {
                                      Grid(-1, 0);
                                  });
    throws<std::invalid_argument>([]
                                  {
                                      Grid(1, -1);
                                  });
    throws<std::out_of_range>([]
                              {
                                  Grid(0, 3, {{0, 0}});
                              });
    throws<std::out_of_range>([]
                              {
                                  Grid(2, 3, {{-1, 1}});
                              });
    throws<std::out_of_range>([]
                              {
                                  Grid(2, 3, {{1, 3}});
                              });
    throws<std::out_of_range>([&]
                              {
                                  d.component(1, -1);
                              });
    throws<std::out_of_range>([&]
                              {
                                  d.same(m - 2, m - 1, m, 0);
                              });
    throws<std::out_of_range>([&]
                              {
                                  d.component_size(-1);
                              });
    throws<std::out_of_range>([&]
                              {
                                  d.component_size(1);
                              });
#endif
}
}

int main()
{
    for (int h = 0; h <= 4; ++h)
    {
        for (int w = 0; w <= 4; ++w)
        {
            for (int mask = 0; mask < (1 << (h * w)); ++mask)
            {
                std::vector<Cell> walls;
                for (int p = 0; p < h * w; ++p)
                {
                    if ((mask >> p) & 1)
                    {
                        walls.push_back({p / w, p % w});
                    }
                }
                check(h, w, walls, false);
                check(h, w, walls, true);
            }
        }
    }
    std::mt19937 engine(413);
    for (int t = 0; t < 700; ++t)
    {
        int h = 1 + static_cast<int>(engine() % 34);
        int w = 1 + static_cast<int>(engine() % 66);
        std::vector<Cell> walls;
        const int k = static_cast<int>(engine() % (2 * h * w));
        for (int j = 0; j < k; ++j)
        {
            walls.push_back({static_cast<int>(engine() % h), static_cast<int>(engine() % w)});
        }
        check(h, w, walls, false);
        check(h, w, walls, true);
    }
    // 索引の切り替えをまたぐ右端の個数。一様な長さと偏った長さの両方を試す。
    for (int w : {2047, 2048, 2049, 4096})
    {
        std::vector<Cell> walls;
        for (int c = 1; c < w; c += 2)
        {
            walls.push_back({0, c});
        }
        check(1, w, walls, false);
        Grid a(1, w, walls);
        Grid b(std::move(a)), c;
        c = b;
        assert(c.component(0, 1110) == 555 && b.component(0, 1111) == -1);
        std::reverse(walls.begin(), walls.end());
        check(7, w, walls, true);
    }
    std::vector<Cell> walls;
    for (int i = 0; i < 3000; ++i)
    {
        walls.push_back({i * 91, i * 173});
    }
    const int m = std::numeric_limits<int>::max();
    const Grid large(m, m, walls);
    for (auto [r, c] : walls)
    {
        assert(large.component(r, c) == -1);
        assert(large.component(r, c + 1) == 0);
    }
    assert(large.component_size(0) == Area{m} * m - 3000);
    edges();
}
