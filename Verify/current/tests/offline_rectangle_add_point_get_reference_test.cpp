// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Offline_Rectangle_Add_Point_Get.cpp"
#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <variant>
#include <vector>

int main()
{
    using sirkit::offline_rectangle_add_point_get;
    using sirkit::RectangleAdd;
    using sirkit::RectangleAddPointGetOperation;
    using sirkit::RectanglePointGet;
    const auto brute_force = [](std::vector<RectangleAdd> rectangles,
                                const std::vector<RectangleAddPointGetOperation> &operations)
    {
        std::vector<std::int64_t> answers;
        for (const auto &operation : operations)
        {
            if (const auto *add = std::get_if<RectangleAdd>(&operation))
            {
                rectangles.push_back(*add);
                continue;
            }
            const auto [x, y] = std::get<RectanglePointGet>(operation);
            std::uint64_t sum = 0;
            for (const auto &[left, bottom, right, top, weight] : rectangles)
            {
                if (left <= x && x < right && bottom <= y && y < top)
                {
                    sum += static_cast<std::uint64_t>(weight);
                }
            }
            answers.push_back(std::bit_cast<std::int64_t>(sum));
        }
        return answers;
    };

    assert(offline_rectangle_add_point_get({}, {}).empty());
    {
        const std::vector<RectangleAddPointGetOperation> operations{RectanglePointGet{2, 4}, RectanglePointGet{0, 0}};
        assert((offline_rectangle_add_point_get({}, operations) == std::vector<std::int64_t>{0, 0}));
    }

    {
        const std::vector<RectangleAdd> initial{{-1, -1, 1, 1, 3}, {-1, -1, 1, 1, 3}};
        const std::vector<RectangleAddPointGetOperation> operations{
            RectanglePointGet{-1, -1},
            RectanglePointGet{1, -1},
            RectanglePointGet{-1, 1},
            RectangleAdd{-1, -1, 1, 1, -10},
            RectanglePointGet{-1, -1},
            RectangleAdd{-1, -1, 1, -1, 20},
            RectangleAdd{0, -3, 0, 4, 21},
            RectangleAdd{-1, -1, 1, 1, 0},
            RectanglePointGet{-1, -1},
            RectanglePointGet{1, 1},
            RectangleAdd{-1, -1, 1, 1, 2},
        };
        assert((offline_rectangle_add_point_get(initial, operations) == std::vector<std::int64_t>{6, 0, 0, -4, -4, 0}));
    }
    {
        constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
        constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
        const std::vector<RectangleAdd> initial{{kMin, kMin, kMax, kMax, kMin}};
        const std::vector<RectangleAddPointGetOperation> operations{
            RectanglePointGet{kMin, kMin},
            RectangleAdd{kMin, kMin, kMax, kMax, kMin},
            RectanglePointGet{0, 0},
            RectangleAdd{kMin, kMin, kMax, kMax, kMax},
            RectangleAdd{kMin, kMin, kMax, kMax, 2},
            RectanglePointGet{kMax - 1, kMax - 1},
            RectanglePointGet{kMax, 0},
            RectanglePointGet{0, kMax},
        };
        assert((offline_rectangle_add_point_get(initial, operations) ==
                std::vector<std::int64_t>{kMin, 0, kMin + 1, 0, 0}));
    }

    std::mt19937 random(51977);
    const auto coordinate = [&]()
    {
        return static_cast<int>(random() % 13) - 6;
    };
    const auto rectangle = [&]()
    {
        const auto [left, right] = std::minmax({coordinate(), coordinate()});
        const auto [bottom, top] = std::minmax({coordinate(), coordinate()});
        return RectangleAdd{left, bottom, right, top, static_cast<int>(random() % 33) - 16};
    };
    for (unsigned trial = 0; trial < 5000; ++trial)
    {
        std::vector<RectangleAdd> initial;
        std::vector<RectangleAddPointGetOperation> operations;
        for (unsigned i = 0, n = random() % 14; i < n; ++i)
        {
            initial.push_back(rectangle());
        }
        for (unsigned i = 0, q = random() % 80; i < q; ++i)
        {
            if (random() % 3 == 0)
            {
                operations.emplace_back(rectangle());
            }
            else
            {
                operations.emplace_back(RectanglePointGet{coordinate(), coordinate()});
            }
        }
        assert(offline_rectangle_add_point_get(initial, operations) == brute_force(initial, operations));
    }

    // 同じ x で左右の辺と照会が重なる。分割境界の前後も逐次解と照合する。
    for (int n : {340, 341, 342, 1024})
    {
        std::vector<RectangleAddPointGetOperation> operations;
        for (int i = 0; i < n; ++i)
        {
            if (i % 2 == 0)
            {
                operations.emplace_back(RectangleAdd{-1, -i, 1, i + 1, i % 4 ? i : -i - 1});
            }
            else
            {
                operations.emplace_back(RectanglePointGet{i % 3 - 1, coordinate()});
            }
        }
        assert(offline_rectangle_add_point_get({}, operations) == brute_force({}, operations));
    }
    // 大きな外れ値で y が一つのバケットに集中し、下段では疎な更新を巻き戻す。
    {
        const auto high = std::numeric_limits<std::int64_t>::max();
        const std::vector<RectangleAdd> initial{{0, -1, 1, high / 2, high}};
        std::vector<RectangleAddPointGetOperation> operations{RectanglePointGet{std::int64_t{1} << 40, high}};
        for (int i = 0; i < 50000; ++i)
        {
            if (i % 157 == 0)
            {
                operations.emplace_back(RectangleAdd{0, i, 1, i + 257, high});
            }
            operations.emplace_back(RectanglePointGet{i % 2, i});
        }
        assert(offline_rectangle_add_point_get(initial, operations) == brute_force(initial, operations));
    }

    // 疎な区間を直接計算する上限とその前後。左右の辺、負の重み、末尾の追加を含む。
    for (int count : {31, 32, 33, 255, 256, 257})
    {
        std::vector<RectangleAddPointGetOperation> operations;
        for (int i = 0; i < count; ++i)
        {
            operations.emplace_back(RectangleAdd{-i, -1, i + 1, 2, i % 2 ? -i : i + 1});
            operations.emplace_back(RectanglePointGet{-i, 0});
            operations.emplace_back(RectanglePointGet{i + 1, 1});
        }
        for (int i = 0; i < 600; ++i)
        {
            operations.emplace_back(RectanglePointGet{0, i % 4 - 1});
        }
        operations.emplace_back(RectangleAdd{-1, 0, 1, 1, 5});
        assert(offline_rectangle_add_point_get({}, operations) == brute_force({}, operations));
    }
    // 更新を先頭に集中させる。小区間の逆更新では前半に含まれる点を飛ばす。
    {
        std::vector<RectangleAddPointGetOperation> operations;
        for (int i = 0; i < 300; ++i)
        {
            operations.emplace_back(RectangleAdd{i % 13, i, 15, i + 17, i + 1});
            operations.emplace_back(RectanglePointGet{i % 16, i});
        }
        for (int i = 0; i < 50000; ++i)
        {
            operations.emplace_back(RectanglePointGet{0, i});
        }
        assert(offline_rectangle_add_point_get({}, operations) == brute_force({}, operations));
    }
    // 照会の2倍の更新数を境に分岐数が変わる。各段の端数と末尾の差分を検査する。
    for (int count : {511, 512, 513})
    {
        std::vector<RectangleAdd> initial;
        for (int i = 0; i < count; ++i)
        {
            initial.push_back({0, i % 256 - 128, 10, 128, i % 2 ? -i : i + 1});
        }
        std::vector<RectangleAddPointGetOperation> operations;
        for (int i = 0; i < 256; ++i)
        {
            operations.emplace_back(RectanglePointGet{1, i - 128});
        }
        assert(offline_rectangle_add_point_get(initial, operations) == brute_force(initial, operations));
    }
    // 横方向の帯数が上限の前後。左右の境界そのものと帯の内側を照合する。
    for (int bands : {7, 8, 9})
    {
        std::vector<RectangleAddPointGetOperation> operations;
        for (int i = 0; i < 600; ++i)
        {
            const int l = i % (bands - 1);
            operations.emplace_back(RectangleAdd{2 * l, -5, 2 * l + 2, 5, i - 301});
            operations.emplace_back(RectanglePointGet{i % (2 * bands), i % 13 - 6});
        }
        assert(offline_rectangle_add_point_get({}, operations) == brute_force({}, operations));
    }
    // 更新と照会をまとめて繰り返す。偏った分割、初期分、最後の照会以降の更新も含む。
    for (int batch : {1, 3, 300, 2000})
    {
        std::vector<RectangleAddPointGetOperation> operations;
        for (int block = 0; block < 3; ++block)
        {
            for (int i = 0; i < 301; ++i)
            {
                operations.emplace_back(RectangleAdd{i % 19, -5, 20 + i % 7, 5, i - 149});
            }
            for (int i = 0; i < batch; ++i)
            {
                operations.emplace_back(RectanglePointGet{(i + 15 * block) % 31, i % 13 - 6});
            }
        }
        operations.emplace_back(RectangleAdd{0, 0, 3, 4, 77});
        assert(offline_rectangle_add_point_get({}, operations) == brute_force({}, operations));
    }
    // 中央をまたぐ追加列が区間の4分の3を超え、その後にも追加がある。
    for (int prefix : {0, 5})
    {
        std::vector<RectangleAddPointGetOperation> operations{RectanglePointGet{0, 0}};
        for (int i = 0; i < 601; ++i)
        {
            if (i == prefix || i == 600)
            {
                operations.emplace_back(RectanglePointGet{31, 0});
            }
            operations.emplace_back(RectangleAdd{i % 19, -1, 23, 1, 2});
        }
        operations.emplace_back(RectanglePointGet{14, 0});
        assert(offline_rectangle_add_point_get({}, operations) == brute_force({}, operations));
    }
    // 時間分割の中央が連続する左右の辺の間になる。全ビット幅の基数ソートも通す。
    {
        const auto low = std::numeric_limits<std::int64_t>::min();
        const auto high = std::numeric_limits<std::int64_t>::max();
        std::vector<RectangleAddPointGetOperation> operations;
        for (int i = 0; i < 257; ++i)
        {
            operations.emplace_back(RectangleAdd{low, low, high, high, high});
        }
        for (int i = 0; i < 513; ++i)
        {
            operations.emplace_back(RectanglePointGet{i % 2 ? low : high, i % 3 ? low : high});
        }
        assert(offline_rectangle_add_point_get({}, operations) == brute_force({}, operations));
    }
    for (unsigned trial = 0; trial < 24; ++trial)
    {
        std::vector<RectangleAddPointGetOperation> operations;
        for (unsigned i = 0; i < 1300; ++i)
        {
            if (random() % 5 < trial % 5)
            {
                operations.emplace_back(rectangle());
            }
            else
            {
                operations.emplace_back(RectanglePointGet{coordinate(), coordinate()});
            }
        }
        assert(offline_rectangle_add_point_get({}, operations) == brute_force({}, operations));
    }

    assert(sirkit::detail::CheckedRectangleAddPointGetEventCount(1, 2, 4, 10) == 10);
    for (const auto &count : {std::vector<std::size_t>{0, 0, 11}, {4, 0, 4}, {2, 2, 4}})
    {
        try
        {
            (void)sirkit::detail::CheckedRectangleAddPointGetEventCount(count[0], count[1], count[2], 10);
            assert(false);
        }
        catch (const std::length_error &)
        {
        }
    }

#ifndef SKIP_RUNTIME_CHECKS
    const RectangleAdd reverse_x{1, -1, -1, 1, 5}, reverse_y{-1, 1, 1, -1, 5};
    try
    {
        offline_rectangle_add_point_get({&reverse_x, 1}, {});
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
    try
    {
        const RectangleAddPointGetOperation operation{reverse_y};
        offline_rectangle_add_point_get({}, {&operation, 1});
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
#endif
}
