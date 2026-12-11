// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Weighted_Wavelet_Matrix.cpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
struct PairWeight
{
    int mass = 0, cost = 0;

    friend PairWeight operator+(PairWeight a, PairWeight b)
    {
        return {a.mass + b.mass, a.cost + b.cost};
    }

    friend PairWeight operator-(PairWeight a, PairWeight b)
    {
        return {a.mass - b.mass, a.cost - b.cost};
    }

    bool operator==(const PairWeight &) const = default;
};

void check_packed_word_boundaries()
{
    using Matrix = sirkit::WeightedWaveletMatrix<>;
    for (const std::size_t n : {63, 64, 65, 127, 128, 129})
    {
        std::vector<std::int64_t> keys(n, -1), weights(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            if (i >= 64 || i + 1 == n)
            {
                keys[i] = 7;
            }
            weights[i] = static_cast<std::int64_t>(i) - 60;
        }
        const Matrix matrix(keys, weights);
        for (std::size_t left = 0; left < n; ++left)
        {
            Matrix::CountSum expected{};
            for (std::size_t right = left; right < n; ++right)
            {
                if (keys[right] == -1)
                {
                    ++expected.first;
                    expected.second += weights[right];
                }
                assert(matrix.count_sum_less_equal(left, right + 1, -1) == expected);
            }
        }
    }
}

void check_key_prefixes()
{
    using Matrix = sirkit::WeightedWaveletMatrix<int>;
    const auto always = [](int, const Matrix::CountSum &) { return true; };
    const auto empty = Matrix{}.partition_prefix_by_key(0, 0, always);
    assert(!empty.first_rejected && empty.accepted == Matrix::CountSum{});

    std::mt19937 rng(981374);
    for (const int alphabet_size : {1, 2, 3, 4, 5, 7, 8, 9, 31, 32, 33, 63, 64, 65, 129})
    {
        std::vector<int> keys;
        for (int key = 0; key < alphabet_size; ++key)
        {
            keys.insert(keys.end(), 3, key * 4 + 1);
        }
        std::shuffle(keys.begin(), keys.end(), rng);
        std::vector<std::int64_t> weights(keys.size());
        for (auto &weight : weights)
        {
            weight = rng() % 31;
        }
        const Matrix matrix(keys, weights);
        for (std::size_t query = 0; query < 120; ++query)
        {
            auto left = rng() % (keys.size() + 1);
            auto right = query % 4 == 0 ? left : rng() % (keys.size() + 1);
            if (left > right)
            {
                std::swap(left, right);
            }
            const auto threshold = static_cast<std::int64_t>(rng() % (33 * (right - left + 1)));
            // 候補キーと区間内で選んだ重みの両方に依存し、空区間でも偽になり得る。
            const auto accepts = [threshold](int candidate, const Matrix::CountSum &prefix)
            {
                return candidate + prefix.second <= threshold;
            };
            std::optional<int> first_rejected;
            Matrix::CountSum accepted{};
            for (int rank = 0; rank < alphabet_size; ++rank)
            {
                const auto key = rank * 4 + 1;
                auto next = accepted;
                for (auto i = left; i < right; ++i)
                {
                    if (keys[i] == key)
                    {
                        ++next.first;
                        next.second += weights[i];
                    }
                }
                if (!accepts(key, next))
                {
                    first_rejected = key;
                    break;
                }
                accepted = next;
            }
            std::size_t calls = 0;
            const auto result = matrix.partition_prefix_by_key(left, right, [&](int key, const Matrix::CountSum &prefix)
            {
                ++calls;
                return accepts(key, prefix);
            });
            assert(result.first_rejected == first_rejected && result.accepted == accepted);
            assert(calls <= 1 + static_cast<std::size_t>(std::bit_width(static_cast<unsigned>(alphabet_size - 1))));
        }
    }
}

void check_large_key_compression()
{
    using I = std::int64_t;
    using Matrix = sirkit::WeightedWaveletMatrix<I>;
    constexpr auto low = std::numeric_limits<I>::min();
    constexpr auto high = std::numeric_limits<I>::max();
    std::mt19937 rng(1679);
    for (const std::size_t n : {8191, 8192})
    {
        std::vector<I> ascending(n), weights(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            ascending[i] = low + static_cast<I>(2 * (i / 3));
            weights[i] = static_cast<I>(i % 101) - 50;
        }
        const auto check = [&](const std::vector<I> &keys)
        {
            const Matrix matrix(keys, weights);
            for (const auto bound : {low, low + 2, low + 4110, low + 6000, high - 1, high})
            {
                Matrix::CountSum less{}, equal{};
                for (std::size_t i = 1; i + 1 < n; ++i)
                {
                    if (keys[i] <= bound)
                    {
                        ++equal.first;
                        equal.second += weights[i];
                    }
                    if (keys[i] < bound)
                    {
                        ++less.first;
                        less.second += weights[i];
                    }
                }
                assert(matrix.count_sum_less_equal(1, n - 1, bound) == equal);
                assert(matrix.count_sum_less(1, n - 1, bound) == less);
            }
        };
        check(ascending);
        auto keys = ascending;
        std::reverse(keys.begin(), keys.end());
        check(keys);
        std::shuffle(keys.begin(), keys.end(), rng);
        check(keys);
        // The packed threshold is inclusive and handles duplicate keys in a bucket.
        keys.front() = low;
        keys[1] = low + std::numeric_limits<std::uint32_t>::max();
        check(keys);
        ++keys[1];
        check(keys);
        keys[1] = high;
        check(keys);

        keys.assign(n, low + 4110);
        keys[1] = keys[3] = low;
        keys[2] = keys[4] = high - 1;
        check(keys);
        // The probes still agree, but the number of exceptions exceeds the budget.
        std::fill(keys.begin() + 1, keys.begin() + n / 4, low + 2);
        check(keys);
        for (const auto sample : {2 * (n / 4), 3 * (n / 4)})
        {
            keys[sample] = low;
            check(keys);
            keys[sample] = low + 4110;
        }
    }
}

void check_shared_query_prefix()
{
    using Matrix = sirkit::WeightedWaveletMatrix<int>;
    std::mt19937 rng(45038);
    for (const int distinct : {15, 16, 17})
    {
        std::vector<int> keys;
        for (int key = 0; key < distinct; ++key)
        {
            keys.insert(keys.end(), 5, key * 2);
        }
        std::shuffle(keys.begin(), keys.end(), rng);
        std::vector<std::int64_t> weights(keys.size());
        for (auto &weight : weights)
        {
            weight = static_cast<int>(rng() % 31) - 15;
        }
        const Matrix matrix(keys, weights);
        for (std::size_t left = 0; left < keys.size(); left += 3)
        {
            const auto right = std::min(left + 11, keys.size());
            for (int low = -1; low <= 2 * distinct; ++low)
            {
                for (int high = low + 1; high <= 2 * distinct; ++high)
                {
                    Matrix::CountSum expected{};
                    for (auto i = left; i < right; ++i)
                    {
                        if (low <= keys[i] && keys[i] < high)
                        {
                            ++expected.first;
                            expected.second += weights[i];
                        }
                    }
                    assert(matrix.count_sum(left, right, low, high) == expected);
                }
            }
        }
    }
}
}

int main()
{
    check_packed_word_boundaries();
    check_key_prefixes();
    check_large_key_compression();
    check_shared_query_prefix();
    using Matrix = sirkit::WeightedWaveletMatrix<>;
    using I = std::int64_t;
    constexpr I kLow = std::numeric_limits<I>::min();
    constexpr I kHigh = std::numeric_limits<I>::max();

    const Matrix empty;
    assert(empty.empty() && empty.size() == 0 && empty.sum(0, 0) == 0);
    assert(empty.count_sum_less(0, 0, kHigh) == Matrix::CountSum{});
    assert(empty.count_sum_less_equal(0, 0, kLow) == Matrix::CountSum{});

    const std::array<I, 7> keys{kLow, -2, 1, 1, kHigh, kHigh, 5};
    const std::array<I, 7> weights{9, -2, 5, -10, 8, -2, 4};
    const Matrix matrix(keys, weights);
    assert(!matrix.empty() && matrix.size() == 7 && matrix.sum(0, 7) == 12);
    assert(matrix.count_sum_less(0, 7, kLow) == Matrix::CountSum{});
    assert((matrix.count_sum_less_equal(0, 7, kLow) == Matrix::CountSum{1, 9}));
    assert((matrix.count_sum_less(0, 7, kHigh) == Matrix::CountSum{5, 6}));
    assert((matrix.count_sum_less_equal(0, 7, kHigh) == Matrix::CountSum{7, 12}));
    assert((matrix.count_sum(1, 6, 1, kHigh) == Matrix::CountSum{2, -5}));
    assert(matrix.count_sum(1, 6, 5, 5) == Matrix::CountSum{});
    assert(matrix.count_sum(1, 6, 6, 5) == Matrix::CountSum{});
    assert(matrix.count_sum(3, 3, kLow, kHigh) == Matrix::CountSum{});

    const std::array<I, 4> equal{-7, -7, -7, -7};
    const Matrix singleton(equal, std::array<I, 4>{1, 2, 3, 4});
    assert((singleton.count_sum_less_equal(1, 4, -7) == Matrix::CountSum{3, 9}));
    assert(singleton.count_sum_less(1, 4, -7) == Matrix::CountSum{});

    auto copy = matrix;
    auto moved = std::move(copy);
    assert(copy.empty() && moved.sum(1, 4) == -7);
    auto &move_alias = moved;
    moved = std::move(move_alias);
    copy = moved;
    const auto &copy_alias = copy;
    copy = copy_alias;
    assert(copy.sum(0, 7) == 12);
    moved = std::move(copy);
    assert(copy.empty() && moved.sum(0, 7) == 12);

    const std::array<I, 4> wrap_keys{2, 0, 1, 3};
    const std::array<I, 4> wrap_weights{kHigh, 1, kHigh, kLow};
    const Matrix wrap(wrap_keys, wrap_weights);
    assert(wrap.sum(0, 2) == kLow);
    assert((wrap.count_sum_less_equal(0, 4, 2) == Matrix::CountSum{3, -1}));
    assert((wrap.count_sum(0, 4, 1, 3) == Matrix::CountSum{2, -2}));
    const std::array<std::int8_t, 4> narrow_weights{127, 1, -1, 127};
    const sirkit::WeightedWaveletMatrix<I, std::int8_t> narrow(wrap_keys, narrow_weights);
    assert(narrow.sum(0, 2) == -128);
    assert(narrow.count_sum_less(0, 4, 3).second == 127);

    const std::array<std::string, 4> labels{"a", "c", "b", "a"};
    const std::array<std::string, 2> equal_labels{"abc", "abc"};
    const sirkit::WeightedWaveletMatrix<std::string, I> equal_strings(equal_labels, std::array<I, 2>{4, -1});
    assert(equal_strings.count_sum_less_equal(1, 2, "abc") == (std::pair<std::size_t, I>{1, -1}));
    const std::array<PairWeight, 4> pairs{{{1, 50}, {2, -2}, {3, 10}, {4, 20}}};
    const sirkit::WeightedWaveletMatrix<std::string, PairWeight> custom(labels, pairs);
    assert((custom.sum(0, 4) == PairWeight{10, 78}));
    const auto [count, weight] = custom.count_sum_less_equal(0, 4, std::string{"b"});
    assert((count == 3 && weight == PairWeight{8, 80}));
    assert((custom.count_sum(0, 4, std::string{"b"}, std::string{"c"}) ==
            std::pair<std::size_t, PairWeight>{1, {3, 10}}));
    const auto boundary = custom.partition_prefix_by_key(0, 4, [](const std::string &, const auto &prefix)
    {
        return prefix.second.mass < 8;
    });
    assert((boundary.first_rejected == "b" && boundary.accepted.second == PairWeight{5, 70}));
    assert(boundary.accepted.first == 2);

    // Check bucket boundaries, empty buckets, and the fallback for limits outside the key span.
    for (const I high_offset : {I{0}, kHigh - 40'000})
    {
        constexpr std::size_t n = 1U << 14;
        std::vector<I> sorted_keys(n), mass(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto key = static_cast<I>((i * 13) % n) - static_cast<I>(n);
            sorted_keys[i] = key < -static_cast<I>(n / 2) ? key : key + high_offset;
            mass[i] = static_cast<I>(i % 17) - 6;
        }
        Matrix original(sorted_keys, mass);
        auto copied = original;
        Matrix moved_buckets(std::move(copied));
        assert(copied.empty() && copied.count_sum_less_equal(0, 0, 0) == Matrix::CountSum{});
        constexpr std::size_t left = 173, right = n - 297;
        for (const auto limit : {kLow, -static_cast<I>(n), -1 - static_cast<I>(n / 2), I{-1},
                                 I{0}, high_offset - 1, high_offset, kHigh})
        {
            Matrix::CountSum less{}, equal{};
            for (std::size_t i = left; i < right; ++i)
            {
                if (sorted_keys[i] < limit)
                {
                    ++less.first;
                    less.second += mass[i];
                }
                if (sorted_keys[i] <= limit)
                {
                    ++equal.first;
                    equal.second += mass[i];
                }
            }
            assert(original.count_sum_less(left, right, limit) == less);
            assert(moved_buckets.count_sum_less_equal(left, right, limit) == equal);
        }
        copied = moved_buckets;
        assert(copied.count_sum_less_equal(left, right, kHigh) == moved_buckets.count_sum_less_equal(left, right, kHigh));
    }

    std::mt19937_64 rng(6284357);
    for (int trial = 0; trial < 580; ++trial)
    {
        const auto n = static_cast<std::size_t>(trial % 193);
        const auto coord = [&]
        {
            const auto kind = rng() % 17;
            if (kind == 0)
            {
                return kLow;
            }
            if (kind == 1)
            {
                return kHigh;
            }
            return static_cast<I>(rng() % (1 + trial % 61)) - 30;
        };
        std::vector<I> ordered_keys(n), nonpaired_weights(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            ordered_keys[i] = coord();
            nonpaired_weights[i] = static_cast<I>(rng() % 40'021) - 20'010;
        }
        const Matrix candidate(ordered_keys, nonpaired_weights);
        for (int step = 0; step < 190; ++step)
        {
            const auto [left, right] = std::minmax({rng() % (n + 1), rng() % (n + 1)});
            const auto [lo, hi] = std::minmax({coord(), coord()});
            Matrix::CountSum less{}, at_most{}, inside{};
            I total = 0;
            for (auto i = left; i < right; ++i)
            {
                const auto k = ordered_keys[i];
                const auto w = nonpaired_weights[i];
                total += w;
                if (k < hi)
                {
                    ++less.first;
                    less.second += w;
                    if (lo <= k)
                    {
                        ++inside.first;
                        inside.second += w;
                    }
                }
                if (k <= hi)
                {
                    ++at_most.first;
                    at_most.second += w;
                }
            }
            assert(candidate.sum(left, right) == total);
            assert(candidate.count_sum_less(left, right, hi) == less);
            assert(candidate.count_sum_less_equal(left, right, hi) == at_most);
            assert(candidate.count_sum(left, right, lo, hi) == inside);
        }
    }

    try
    {
        const Matrix bad(keys, std::span<const I>{});
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
    try
    {
        (void)sirkit::detail::CheckedWeightedWaveletSize(static_cast<std::size_t>(std::numeric_limits<int>::max()) + 1);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
#ifndef SKIP_RUNTIME_CHECKS
    for (const auto &[left, right] : {std::pair{3, 1}, std::pair{0, 8}})
    {
        try
        {
            (void)matrix.sum(left, right);
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
        try
        {
            (void)matrix.partition_prefix_by_key(left, right, [](I, const Matrix::CountSum &) { return true; });
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
#endif
}
