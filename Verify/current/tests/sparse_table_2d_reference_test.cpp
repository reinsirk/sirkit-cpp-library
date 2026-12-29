// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Sparse_Table_2D.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <utility>
#include <vector>

namespace
{
// 要素型に等値比較・既定構築・代入を要求しない。演算は入力への参照を返す。
struct Value
{
    int x;
    explicit Value(int value)
        : x(value)
    {
    }
    Value(const Value &) = default;
    Value &operator=(const Value &) = delete;
    bool operator==(const Value &) const = delete;
};

void CheckElementTypes()
{
    std::vector<Value> items;
    for (int i = 0; i < 35; ++i)
    {
        items.emplace_back(34 - i);
    }
    const sirkit::SparseTable2D table(5, 7, items, [](const Value &a, const Value &b) -> const Value &
                                      {
                                          return a.x < b.x ? a : b;
                                      });
    items.clear();
    assert(table.prod(1, 2, 4, 6).x == 8);

    // 参照を返す演算でも、入力の変更や集約値の共有は照会結果に影響しない。
    constexpr auto kSmall = std::numeric_limits<std::int64_t>::min();
    constexpr auto kLarge = std::numeric_limits<std::int64_t>::max();
    std::vector<std::int64_t> limits(65 * 1024, kSmall);
    limits[7 * 1024 + 66] = kLarge;
    const auto maximum = [](const auto &a, const auto &b) -> const auto &
    {
        return std::max(a, b);
    };
    const sirkit::SparseTable2D extremes(65, 1024, limits, maximum);
    std::fill(limits.begin(), limits.end(), 0);
    assert(extremes.prod(7, 4, 65, 70) == kLarge);
    assert(extremes.prod(8, 4, 65, 70) == kSmall);

    std::vector<std::vector<bool>> bits(7, std::vector<bool>(9));
    bits[4][6] = true;
    const sirkit::SparseTable2D any(bits, [](bool a, bool b)
                                    {
                                        return a || b;
                                    });
    assert(any.prod(1, 1, 5, 7));
    assert(!any.prod(1, 1, 5, 6));
}

template <class T, class Op>
void CheckRectangles(const std::vector<T> &values, std::size_t h, std::size_t w, Op op)
{
    const sirkit::SparseTable2D table(h, w, values, op);
    const auto copy = table;
    const auto check = [&](std::size_t top, std::size_t left, std::size_t bottom, std::size_t right)
    {
        T expected = values[top * w + left];
        for (std::size_t row = top; row < bottom; ++row)
        {
            for (std::size_t col = left; col < right; ++col)
            {
                expected = op(expected, values[row * w + col]);
            }
        }
        assert(table.prod(top, left, bottom, right) == expected);
        assert(copy.prod(top, left, bottom, right) == expected);
    };
    constexpr std::array<std::size_t, 10> kLengths{1, 2, 4, 63, 64, 65, 127, 128, 129, 256};
    for (const auto height : kLengths)
    {
        for (const auto width : kLengths)
        {
            if (height > h || width > w)
            {
                continue;
            }
            check(0, 0, height, width);
            check(h - height, w - width, h, w);
        }
    }
    std::mt19937 rng(731);
    for (int i = 0; i < 240; ++i)
    {
        const std::size_t x = rng() % h, y = rng() % h, a = rng() % w, b = rng() % w;
        check(std::min(x, y), std::min(a, b), std::max(x, y) + 1, std::max(a, b) + 1);
    }
}

void CheckRepeatedRows()
{
    constexpr std::size_t kHeight = 385, kWidth = 353;
    std::vector<int> values(kHeight * kWidth);
    std::mt19937 rng(2863);
    for (std::size_t row = 0; row < kHeight; ++row)
    {
        for (std::size_t col = 0; col < kWidth; ++col)
        {
            // 途中だけ異なる行、繰り返す行、毎行異なる末尾を同じ表に置く。
            int x = 7;
            if (col == 19)
            {
                x = static_cast<int>(row % 37);
            }
            else if (col >= 128)
            {
                x = col >= 256 ? static_cast<int>(row) : static_cast<int>(rng() % 100000);
            }
            values[row * kWidth + col] = x;
        }
    }
    const auto maximum = [](auto a, auto b)
    {
        return std::max(a, b);
    };
    CheckRectangles(values, kHeight, kWidth, maximum);
    // 対数表の切り替え、圧縮を始める行数・列数と 512 KiB の境界、端の帯が短くなる場合。
    constexpr std::array<std::pair<std::size_t, std::size_t>, 8> kShapes{
        {{63, 63}, {64, 63}, {64, 64}, {63, 2081}, {64, 2047}, {64, 2048}, {65, 2049}, {2048, 64}}};
    for (const auto &[h, w] : kShapes)
    {
        std::vector<int> grid(h * w);
        for (auto &x : grid)
        {
            x = static_cast<int>(rng() % 45);
        }
        CheckRectangles(grid, h, w, maximum);
    }
    // 1 バイトの要素なら細長い表でも対数をその場で求める。
    std::vector<std::uint8_t> bytes(4096);
    std::iota(bytes.begin(), bytes.end(), std::uint8_t{0});
    CheckRectangles(bytes, 1, bytes.size(), maximum);
    CheckRectangles(bytes, bytes.size(), 1, maximum);

    // 高さ 2 で上から 7 行目か 8 行目（0 始まり）に初めて重複が現れる。
    // 先頭 8 行で共有の有無を調べた後も、右下の要素が常に最大。
    for (std::size_t limit : {7, 8})
    {
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            values[i] = static_cast<int>(std::min(i / kWidth, limit) * kWidth + i % kWidth);
        }
        const sirkit::SparseTable2D plateau(kHeight, kWidth, values, maximum);
        for (std::size_t h : {2, 4, 8, 16})
        {
            for (std::size_t row = 0; row < 12; ++row)
            {
                for (std::size_t col = 0; col + 193 <= kWidth; ++col)
                {
                    assert(plateau.prod(row, col, row + h, col + 193) == values[(row + h - 1) * kWidth + col + 192]);
                }
            }
        }
    }
    // 2 行目から大きな値を置く。高さ 2、幅 128 の表は 226 列で、最後の帯は 2 列。
    // 先頭 8 行の共有率が 1/8、1/4、1/2 になる入力と、後から共有率が下がる入力を調べる。
    // 次の行の末尾 2 列だけにも大きな値を置けば、最後の帯だけを共有する場合を作れる。
    // この場合、行優先に戻すときに後続の帯の移動元と移動先が重なる。
    struct Peak
    {
        std::size_t rows, first, last, tail = 0;
    };
    constexpr std::array<Peak, 9> kPeaks{{
        {1, 0, 64}, {1, kWidth - 2, kWidth}, {1, 0, kWidth},
        {2, 0, kWidth}, {4, 0, kWidth}, {5, 0, kWidth},
        {7, 0, kWidth, 2}, {15, 0, kWidth}, {31, 0, kWidth},
    }};
    for (const auto &[count, first, end, tail] : kPeaks)
    {
        std::vector<std::int64_t> grid(kHeight * kWidth);
        std::iota(grid.begin(), grid.end(), 1);
        constexpr std::int64_t kPeak = 1'000'000;
        for (std::size_t row = 1; row <= count; ++row)
        {
            std::fill_n(grid.begin() + row * kWidth + first, end - first, kPeak);
        }
        std::fill_n(grid.begin() + (count + 2) * kWidth - tail, tail, kPeak);
        const sirkit::SparseTable2D table(kHeight, kWidth, grid, maximum);
        for (std::size_t h : {2, 4, 17, 257})
        {
            for (std::size_t w : {128, 193, 256})
            {
                for (std::size_t row : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 17, 30, 31, 32, 95, 127})
                {
                    for (std::size_t col = 0; col + w <= kWidth; ++col)
                    {
                        const auto last = (row + h - 1) * kWidth + col + w - 1;
                        const bool block = row <= count && col < end && first < col + w;
                        const bool extra = row <= count + 1 && count + 1 < row + h && kWidth - tail < col + w;
                        const auto expected = block || extra ? kPeak : grid[last];
                        assert(table.prod(row, col, row + h, col + w) == expected);
                    }
                }
            }
        }
    }
    std::iota(values.begin(), values.end(), 1);
    CheckRectangles(values, kHeight, kWidth, maximum);
    std::fill(values.begin(), values.end(), 63);
    values[kWidth + 1] = 18;
    CheckRectangles(values, kHeight, kWidth, [](int a, int b)
                    {
                        return std::gcd(a, b);
                    });
    std::fill(values.begin(), values.end(), -6);
    const sirkit::SparseTable2D uniform(kHeight, kWidth, values, maximum);
    assert(uniform.prod(17, 15, 251, 269) == -6);
}
} // namespace

int main()
{
    CheckElementTypes();
    CheckRepeatedRows();
    const auto minimum = [](int lhs, int rhs)
    {
        return std::min(lhs, rhs);
    };
    using Table = sirkit::SparseTable2D<int, decltype(minimum)>;
    std::mt19937 rng(636282);
    const Table zero(std::vector<std::vector<int>>{}, minimum);
    const Table empty_columns(std::vector<std::vector<int>>(3), minimum);
    const Table empty_rows(0, 9, {}, minimum);
    assert(zero.empty() && empty_columns.empty() && empty_columns.height() == 3);
    assert(empty_rows.empty() && empty_rows.width() == 9 && empty_rows.height() == 0);
    for (std::size_t height = 1; height <= 9; ++height)
    {
        for (std::size_t width = 1; width <= 10; ++width)
        {
            std::vector<int> flat(height * width);
            std::vector<std::vector<int>> grid(height, std::vector<int>(width));
            for (std::size_t row = 0; row < height; ++row)
            {
                for (std::size_t col = 0; col < width; ++col)
                {
                    grid[row][col] = static_cast<int>(rng() % 100) - 50;
                    flat[row * width + col] = grid[row][col];
                }
            }
            const Table nested(grid, minimum);
            const sirkit::SparseTable2D contiguous(height, width, flat, minimum);
            assert(nested.height() == height && nested.width() == width && !contiguous.empty());
            for (std::size_t top = 0; top < height; ++top)
            {
                for (std::size_t left = 0; left < width; ++left)
                {
                    for (std::size_t bottom = top + 1; bottom <= height; ++bottom)
                    {
                        for (std::size_t right = left + 1; right <= width; ++right)
                        {
                            int expected = std::numeric_limits<int>::max();
                            for (std::size_t r = top; r < bottom; ++r)
                            {
                                for (std::size_t c = left; c < right; ++c)
                                {
                                    expected = std::min(expected, grid[r][c]);
                                }
                            }
                            assert(nested.prod(top, left, bottom, right) == expected);
                            assert(contiguous.prod(top, left, bottom, right) == expected);
                        }
                    }
                }
            }
        }
    }

    bool area_rejected = false;
    try
    {
        const Table oversized(std::numeric_limits<std::size_t>::max(), 2, {}, minimum);
    }
    catch (const std::length_error &)
    {
        area_rejected = true;
    }
    assert(area_rejected);
#ifndef SKIP_RUNTIME_CHECKS
    bool flat_rejected = false;
    try
    {
        const Table incomplete(2, 2, {}, minimum);
    }
    catch (const std::invalid_argument &)
    {
        flat_rejected = true;
    }
    assert(flat_rejected);
    bool ragged_rejected = false;
    try
    {
        const Table ragged(std::vector<std::vector<int>>{{3}, {8, 9}}, minimum);
    }
    catch (const std::invalid_argument &)
    {
        ragged_rejected = true;
    }
    assert(ragged_rejected);
    Table grid(std::vector<std::vector<int>>{{5, 3}, {8, 7}}, minimum);
    constexpr std::array<std::array<std::size_t, 4>, 4> kInvalid{{{0, 0, 0, 1}, {0, 0, 1, 0}, {0, 0, 3, 1}, {0, 0, 1, 3}}};
    for (const auto &[top, left, bottom, right] : kInvalid)
    {
        bool rejected = false;
        try
        {
            (void)grid.prod(top, left, bottom, right);
        }
        catch (const std::out_of_range &)
        {
            rejected = true;
        }
        assert(rejected);
    }
    const Table moved = std::move(grid);
    assert(moved.prod(0, 0, 2, 2) == 3);
    bool moved_rejected = false;
    try
    {
        (void)grid.prod(0, 0, 1, 1);
    }
    catch (const std::out_of_range &)
    {
        moved_rejected = true;
    }
    assert(moved_rejected);
#endif
}
