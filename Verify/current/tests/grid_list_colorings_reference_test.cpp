// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_GRID_LIST_COLORINGS_DEFINED
#include "../../../Algorithm/Grid_List_Colorings.cpp"
#endif
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using sirkit::count_grid_list_colorings;
using Grid = std::vector<std::vector<int>>;
using I = std::int64_t;
constexpr I kMax = std::numeric_limits<I>::max();
constexpr I kEdge = I{1} << 31;
constexpr std::array<I, 8> kMods{1, 2, 3, 6, kEdge - 1, kEdge, kEdge + 1, kMax};

void require(bool result)
{
    if (!result)
    {
        std::abort();
    }
}

Grid transpose(const Grid &a)
{
    Grid result(a.front().size(), std::vector<int>(a.size()));
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        for (std::size_t j = 0; j < result.size(); ++j)
        {
            result[j][i] = a[i][j];
        }
    }
    return result;
}

void check(const Grid &a, I mod, I expected)
{
    const auto actual = count_grid_list_colorings(a, mod);
    if (actual != expected)
    {
        std::cerr << "mod=" << mod << " expected=" << expected << " actual=" << actual << '\n';
        for (const auto &row : a)
        {
            for (int mask : row)
            {
                std::cerr << mask;
            }
            std::cerr << '\n';
        }
        std::abort();
    }
}

template <class Error>
void reject(const Grid &a, I mod)
{
    try
    {
        (void)count_grid_list_colorings(a, mod);
        std::abort();
    }
    catch (const Error &)
    {
    }
}

// 4行4列以下では各マスの色を全探索し、最後に一度だけ剰余を取る。
I brute_force(Grid a)
{
    const auto w = a.front().size();
    const auto visit = [&](const auto &self, std::size_t p) -> I
    {
        const auto i = p / w, j = p % w;
        if (i == a.size())
        {
            return 1;
        }
        const int mask = a[i][j];
        I count = 0;
        for (int c : {1, 2, 4})
        {
            if ((mask & c) && (!i || c != a[i - 1][j]) && (!j || c != a[i][j - 1]))
            {
                a[i][j] = c;
                count += self(self, p + 1);
            }
        }
        a[i][j] = mask;
        return count;
    };
    return visit(visit, 0);
}

I add(I a, I b, I mod)
{
    return a < mod - b ? a + b : a - (mod - b);
}

// 1行全体の彩色を列挙し、直前の行の全候補と比較する。
// 1マスを3ビットにしておくと、2行のANDが0なら同じ列で色が重ならない。
I complete_rows(const Grid &grid, I mod)
{
    using State = std::pair<std::uint32_t, I>;
    std::vector<State> states{{0, 1 % mod}};
    for (const auto &row : grid)
    {
        std::vector<State> next;
        const auto enumerate = [&](const auto &self, std::size_t j, std::uint32_t word) -> void
        {
            if (j < row.size())
            {
                for (unsigned c : {1U, 2U, 4U})
                {
                    if ((row[j] & c) && !(word & c))
                    {
                        self(self, j + 1, (word << 3) | c);
                    }
                }
                return;
            }
            I ways = 0;
            for (const auto &[prev, count] : states)
            {
                if (!(word & prev))
                {
                    ways = add(ways, count, mod);
                }
            }
            next.emplace_back(word, ways);
        };
        enumerate(enumerate, 0, 0);
        states.swap(next);
    }
    I result = 0;
    for (const auto &[word, count] : states)
    {
        result = add(result, count, mod);
    }
    return result;
}

void tiny()
{
    // 2行3列の許可集合を全列挙。縦横を入れ替えた場合と法の切り替えも調べる。
    Grid a(2, std::vector<int>(3));
    for (unsigned mask = 0; mask < (1U << 18); ++mask)
    {
        unsigned code = mask;
        for (auto &row : a)
        {
            for (auto &cell : row)
            {
                cell = code & 7U;
                code >>= 3;
            }
        }
        const I expected = brute_force(a);
        check(a, kMax, expected);
        const I mod = kMods[(mask ^ (mask >> 9)) % kMods.size()];
        check(transpose(a), mod, expected % mod);
    }
}

void random_inputs()
{
    std::mt19937 gen(37911331);
    for (int t = 0; t < 800; ++t)
    {
        Grid a(1 + gen() % 4, std::vector<int>(1 + gen() % 4));
        for (auto &row : a)
        {
            for (auto &x : row)
            {
                x = gen() % 3 == 0 ? 7 : 1 + static_cast<int>(gen() % 7);
            }
        }
        const I mod = kMods[t % kMods.size()];
        const I expected = brute_force(a);
        check(a, mod, expected % mod);
        require(complete_rows(a, kMax) == expected);
    }
    constexpr int choices[] = {3, 5, 6, 7, 7};
    for (int t = 0; t < 140; ++t)
    {
        const std::size_t w = 6 + gen() % 4;
        Grid a(w + gen() % 6, std::vector<int>(w));
        for (auto &row : a)
        {
            for (auto &x : row)
            {
                x = choices[gen() % 5];
            }
        }
        const I mod = kMods[t % kMods.size()];
        const I expected = complete_rows(a, mod);
        check(a, mod, expected);
        check(transpose(a), mod, expected);
        std::reverse(a.begin(), a.end());
        check(a, mod, expected);
    }
}

void limits()
{
    check({}, 1, 0);
    check({}, 2, 1);
    check({{}, {}}, 3, 1);
    check({{1, 6, 3}, {6, 7, 4}}, 5, 3);
    check({{1, 2}, {4, 1}}, kMax, 1);
    check({{0, 7}}, kMax, 0);
    check({{7, 1}, {7, 1}}, kMax, 0);
    check(Grid(3, std::vector<int>(3, 7)), 998244353, 246);
    // 全色が選べる正方形と長方形。期待値は行単位のDPで求めた。
    check(Grid(14, std::vector<int>(14, 7)), 998244353, 285497475);
    check(Grid(10, std::vector<int>(10, 7)), kEdge, 1862297220);
    check(Grid(10, std::vector<int>(10, 7)), kEdge + 1, 1399402320);
    check(Grid(11, std::vector<int>(12, 7)), kMax, 3873813575580092775);
    // 2色だけなら市松模様が2通り。同じ側の2マスに異なる色を強制すると矛盾する。
    Grid a(20, std::vector<int>(20, 5));
    check(a, kMax, 2);
    check(a, 2, 0);
    a[0][0] = 1;
    check(a, kMax, 1);
    a[1][1] = 4;
    check(a, kMax, 0);
    a[0][0] = 5;
    a[1][3] = 1;
    check(a, 6, 0);
    // 最初の行が一部固定でも、途中で状態数が増える。
    a.assign(8, std::vector<int>(8, 7));
    a[0].assign({1, 2, 4, 1, 2, 4, 1, 2});
    for (const auto mod : kMods)
    {
        check(a, mod, complete_rows(a, mod));
    }
    // 1列の新しいマスには2通り、2列の新しい行には3通りの塗り方がある。
    constexpr std::size_t n = 100000;
    for (const auto mod : {kEdge, kEdge + 1, kMax})
    {
        I path = 3, ladder = 6;
        for (std::size_t i = 1; i < n; ++i)
        {
            path = add(path, path, mod);
            ladder = add(ladder, add(ladder, ladder, mod), mod);
        }
        check(Grid(1, std::vector<int>(n, 7)), mod, path);
        check(Grid(2, std::vector<int>(n, 7)), mod, ladder);
    }

    reject<std::length_error>(Grid(21, std::vector<int>(21, 7)), 1);
    reject<std::invalid_argument>({}, 0);
    reject<std::invalid_argument>({{7}}, std::numeric_limits<I>::min());
#ifndef SKIP_RUNTIME_CHECKS
    reject<std::invalid_argument>({{1}, {}}, 3);
    reject<std::invalid_argument>({{}, {2}}, 2);
    reject<std::invalid_argument>({{0, 8}}, 2);
    reject<std::invalid_argument>({{1, 1}, {7, -1}}, 1);
    reject<std::invalid_argument>({{std::numeric_limits<int>::min()}}, 2);
#endif
}
} // namespace

int main()
{
    limits();
    tiny();
    random_inputs();
}
