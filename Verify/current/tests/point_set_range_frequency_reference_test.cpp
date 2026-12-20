// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Point_Set_Range_Frequency.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

int main()
{
    using Value = std::int64_t;
    using sirkit::PointSetRangeFrequency;
    constexpr auto kLow = std::numeric_limits<Value>::lowest();
    constexpr auto kHigh = std::numeric_limits<Value>::max();

    PointSetRangeFrequency<Value> empty(std::span<const Value>{});
    assert(empty.size() == 0);
    assert(empty.count(0, 0, kHigh) == 0);

    const std::vector<Value> initial{kLow, 4, 4, kHigh, 4};
    PointSetRangeFrequency<Value> frequency(initial);
    assert(frequency.size() == initial.size());
    assert(frequency.get(0) == kLow);
    assert(frequency.count(1, 4, 4) == 2);
    assert(frequency.count(2, 5, 4) == 2);
    assert(frequency.count(0, 5, kHigh) == 1);
    assert(frequency.count(0, 5, -3) == 0);
    frequency.set(1, 4);
    frequency.set(2, kLow);
    assert(frequency.get(2) == kLow);
    assert(frequency.count(0, 2, kLow) == 1);
    assert(frequency.count(0, 5, kLow) == 2);
    frequency.set(3, -3);
    assert(frequency.count(0, 5, kHigh) == 0);
    assert(frequency.count(0, 5, -3) == 1);

    auto copy = frequency;
    copy.set(2, kHigh);
    assert(frequency.get(2) == kLow);
    assert(copy.get(2) == kHigh);
    const auto moved = std::move(copy);
    assert(moved.count(2, 3, kHigh) == 1);

    std::mt19937_64 rng(5981143);
    for (int trial = 0; trial < 350; ++trial)
    {
        std::vector<Value> values(trial % 47 + 1);
        for (auto &value : values)
        {
            value = static_cast<Value>(rng() % 37) - 18;
        }
        PointSetRangeFrequency<Value> random_frequency(values);
        for (int step = 0; step < 220; ++step)
        {
            const auto position = rng() % values.size();
            auto value = static_cast<Value>(rng() % 59) - 29;
            if (step % 7 == 0)
            {
                value = step % 2 == 0 ? kHigh : kLow;
            }
            if (step % 3 != 0)
            {
                values[position] = value;
                random_frequency.set(position, value);
                assert(random_frequency.get(position) == value);
            }
            const auto [left, right] = std::minmax({rng() % (values.size() + 1), rng() % (values.size() + 1)});
            const auto expected = std::count(values.begin() + left, values.begin() + right, value);
            assert(random_frequency.count(left, right, value) == static_cast<std::size_t>(expected));
            assert(random_frequency.count(0, values.size(), values[position]) ==
                   static_cast<std::size_t>(std::count(values.begin(), values.end(), values[position])));
        }
    }

    using Operation = sirkit::PointSetRangeFrequencyOperation<Value>;
    for (std::size_t n : {16, 17, 128})
    {
        const std::vector<Value> initial(n, kLow);
        assert(sirkit::point_set_range_frequencies<Value>(initial, std::array{Operation::set(0, 1)}).empty());
        assert(sirkit::point_set_range_frequencies<Value>(initial, std::array{Operation::count(0, n, 1)}) ==
               std::vector<std::uint32_t>{0});
        const std::array ops{Operation::count(0, n, 1), Operation::set(0, 1), Operation::set(0, 1),
                             Operation::count(0, n, 1), Operation::set(0, kLow), Operation::count(0, n, kLow)};
        assert((sirkit::point_set_range_frequencies<Value>(initial, ops) ==
                std::vector<std::uint32_t>{0, 1, static_cast<std::uint32_t>(n)}));
    }
    // 160 件の境界と、まばらな値の処理後に同じワードを再利用する場合。
    for (std::size_t count : {159, 160, 161})
    {
        std::vector<Value> sparse(131072, 0);
        std::fill_n(sparse.begin(), count, kLow);
        std::fill_n(sparse.begin() + count, count, kHigh);
        const std::array ops{Operation::count(0, sparse.size(), kLow), Operation::count(0, 64, kHigh),
                             Operation::set(63, kHigh), Operation::count(63, 65, kHigh)};
        assert((sirkit::point_set_range_frequencies<Value>(sparse, ops) ==
                std::vector<std::uint32_t>{static_cast<std::uint32_t>(count), 0, 1}));
        assert(sirkit::point_set_range_frequencies<Value>(sparse, std::array{ops[0]})[0] == count);
    }
    const std::vector<Value> dense(1024, 0);
    std::vector<Operation> later(180, Operation::count(0, 1024, 0));
    later.insert(later.begin(), Operation::set(0, 0));
    assert(sirkit::point_set_range_frequencies<Value>(dense, later) == std::vector<std::uint32_t>(180, 1024));
    // 一方の値だけに初期値が集中し、更新回数が多い場合と少ない場合。
    const std::vector<Value> clustered(8192, kLow);
    for (int changes : {2, 400})
    {
        std::vector<Operation> ops;
        std::vector<std::uint32_t> expected;
        for (int i = 0; i < changes; ++i)
        {
            ops.push_back(Operation::set(127, i % 2 == 0 ? kHigh : kLow));
        }
        for (int i = 0; i < 201; ++i)
        {
            ops.push_back(Operation::count(127, 8192, kLow));
            ops.push_back(Operation::count(127, 8192, kHigh));
            expected.push_back(8065);
            expected.push_back(0);
        }
        assert(sirkit::point_set_range_frequencies<Value>(clustered, ops) == expected);
    }
    const std::vector<Value> batch_initial(128, kLow);
    auto batch_values = batch_initial;
    std::vector<Operation> operations{Operation::count(0, 128, 1), Operation::count(32, 32, kLow)};
    std::vector<std::uint32_t> answers{0, 0};
    for (int i = 0; i < 600; ++i)
    {
        const auto index = rng() % batch_values.size();
        const auto value = i % 3 == 0 ? kLow : i % 5 == 0 ? kHigh : static_cast<Value>(rng() % 19);
        operations.push_back(Operation::set(index, value));
        batch_values[index] = value;
        const auto [left, right] = std::minmax({rng() % 129, rng() % 129});
        operations.push_back(Operation::count(left, right, value));
        answers.push_back(static_cast<std::uint32_t>(std::count(batch_values.begin() + left, batch_values.begin() + right, value)));
    }
    // This value has a large event group with no query.
    for (std::size_t i = 0; i < 128; ++i)
    {
        operations.push_back(Operation::set(i, -400));
    }
    assert(sirkit::point_set_range_frequencies<Value>(batch_initial, operations) == answers);
    const std::vector<Value> unqueried(8192, kLow);
    std::vector<Operation> one_value{Operation::count(0, unqueried.size(), kHigh)};
    for (std::size_t i = 0; i < 84; ++i)
    {
        one_value.push_back(Operation::set(i, kHigh));
        one_value.push_back(Operation::set(i + 200, 1));
    }
    one_value.push_back(Operation::count(0, unqueried.size(), kHigh));
    one_value.push_back(Operation::set(63, kLow));
    one_value.push_back(Operation::count(62, 65, kHigh));
    assert((sirkit::point_set_range_frequencies<Value>(unqueried, one_value) ==
            std::vector<std::uint32_t>{0, 84, 2}));

    const std::vector<Operation> only_queries(256, Operation::count(0, 128, kLow));
    assert(sirkit::point_set_range_frequencies<Value>(batch_initial, only_queries) ==
           std::vector<std::uint32_t>(only_queries.size(), 128));
    assert(sirkit::point_set_range_frequencies<Value>({}, std::array{Operation::count(0, 0, kHigh)}) ==
           std::vector<std::uint32_t>{0});
    assert(sirkit::point_set_range_frequencies<Value>({}, {}).empty());

    sirkit::detail::CheckPointSetRangeFrequencySize(9, 9);
    try
    {
        sirkit::detail::CheckPointSetRangeFrequencySize(10, 9);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }

#ifndef SKIP_RUNTIME_CHECKS
    try
    {
        (void)empty.get(0);
        assert(false);
    }
    catch (const std::out_of_range &)
    {
    }
    try
    {
        frequency.set(5, 0);
        assert(false);
    }
    catch (const std::out_of_range &)
    {
    }
    for (const auto &[left, right] : {std::pair{2, 1}, std::pair{0, 6}})
    {
        try
        {
            (void)frequency.count(left, right, 0);
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
    for (const auto operation : {Operation::set(5, 1), Operation::count(2, 1, 4), Operation::count(0, 6, 4)})
    {
        try
        {
            (void)sirkit::point_set_range_frequencies<Value>(initial, std::array{operation});
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
#endif
}
