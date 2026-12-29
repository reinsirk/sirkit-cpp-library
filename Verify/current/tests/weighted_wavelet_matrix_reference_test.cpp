// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Weighted_Wavelet_Matrix.cpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>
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

struct Price
{
    explicit Price(int initial) : value(initial) {}
    auto operator<=>(const Price &) const = default;

    int value;
};

struct Quantity
{
    static inline bool reject_copy = false;

    Quantity() = default;
    explicit Quantity(int initial) : value(initial) {}
    Quantity(const Quantity &other) : value(other.value)
    {
        if (reject_copy)
        {
            throw std::runtime_error("copying weight");
        }
    }
    Quantity &operator=(const Quantity &) = default;

    friend Quantity operator+(const Quantity &a, const Quantity &b)
    {
        return Quantity(a.value + b.value);
    }

    friend Quantity operator-(const Quantity &a, const Quantity &b)
    {
        return Quantity(a.value - b.value);
    }

    int value = 0;
};

void check_copy_failure()
{
    using Matrix = sirkit::WeightedWaveletMatrix<Price, Quantity>;
    const Matrix source(std::array{Price(2), Price(0), Price(1), Price(2)},
                        std::array{Quantity(3), Quantity(-5), Quantity(2), Quantity(1)});
    Matrix target(std::array{Price(7), Price(7)}, std::array{Quantity(1), Quantity(2)});
    Quantity::reject_copy = true;
    try
    {
        target = source;
        assert(false);
    }
    catch (const std::runtime_error &)
    {
        Quantity::reject_copy = false;
    }
    assert(target.size() == 2 && target.sum(0, 2).value == 3);
    assert(target.kth_smallest(0, 2, 1) == Price(7));
    assert(source.count_sum_equal(0, 4, Price(2)).second.value == 4);
    target = source;
    assert(target.kth_smallest(0, 4, 1) == Price(1));
    assert(target.count_sum(0, 4, Price(0), Price(2)).second.value == -3);
}

void check_packed_word_boundaries()
{
    using Matrix = sirkit::WeightedWaveletMatrix<>;
    for (const std::size_t n : {63, 64, 65, 127, 128, 129})
    {
        std::vector<std::int64_t> keys(n, -1), weights(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            if (i % 3 == 2 || i == 64 || i + 1 == n)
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
    for (const std::size_t n : {255, 256, 8191, 8192})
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
        // 最小値からの差が32ビットに収まる境界と、符号付き整数の全域を確認する。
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

template <class I, class S = I>
void check_value_weights(const std::vector<I> &keys)
{
    using Matrix = sirkit::WeightedWaveletMatrix<I, S>;
    using CountSum = typename Matrix::CountSum;
    using U = std::make_unsigned_t<S>;
    std::vector<I> distinct = keys;
    std::sort(distinct.begin(), distinct.end());
    distinct.erase(std::unique(distinct.begin(), distinct.end()), distinct.end());
    const std::vector<S> weights(keys.begin(), keys.end());
    const Matrix original(keys, weights);
    auto copied = original;
    Matrix matrix;
    matrix = std::move(copied);
    assert(copied.empty());
    assert(copied.sum(0, 0) == 0);

    std::mt19937_64 rng(86923);
    for (std::size_t step = 0; step < 36; ++step)
    {
        auto left = step < 8 ? 0 : rng() % (keys.size() + 1);
        auto right = step < 8 ? keys.size() : rng() % (keys.size() + 1);
        if (left > right)
        {
            std::swap(left, right);
        }
        if (step == 8)
        {
            right = left;
        }
        if (step >= 9 && step <= 11 && keys.size() >= 20)
        {
            left = 3;
            right = left + 15 + step - 9;
        }
        const auto upper = step < distinct.size() ? distinct[step] : keys[rng() % keys.size()];
        const auto lower = std::min(upper, keys[rng() % keys.size()]);
        const auto scan = [&](auto predicate)
        {
            std::size_t count = 0;
            U sum = 0;
            for (auto i = left; i < right; ++i)
            {
                if (predicate(keys[i]))
                {
                    ++count;
                    sum += static_cast<U>(keys[i]);
                }
            }
            return CountSum{count, std::bit_cast<S>(sum)};
        };
        const auto through = scan([&](I key) { return key <= upper; });
        assert(matrix.sum(left, right) == scan([](I) { return true; }).second);
        assert(matrix.count_sum_less_equal(left, right, upper) == through);
        assert(matrix.count_sum_less(left, right, upper) == scan([&](I k) { return k < upper; }));
        assert(matrix.count_sum_equal(left, right, upper) == scan([&](I k) { return k == upper; }));
        assert(matrix.count_sum(left, right, lower, upper) == scan([&](I k) { return lower <= k && k < upper; }));
        const auto next = std::upper_bound(distinct.begin(), distinct.end(), upper);
        std::size_t calls = 0;
        const auto result = matrix.partition_prefix_by_key(left, right, [&](I key, const CountSum &sum)
        {
            ++calls;
            assert(sum == scan([&](I k) { return k <= key; }));
            return key <= upper;
        });
        assert(calls <= 1 + static_cast<std::size_t>(std::bit_width(distinct.size() - 1)));
        assert(result.accepted == through);
        assert((next == distinct.end()) == !result.first_rejected);
        if (next != distinct.end())
        {
            assert(result.first_rejected == *next);
        }
        if (left < right)
        {
            std::vector<I> window(keys.begin() + left, keys.begin() + right);
            const auto k = rng() % window.size();
            std::nth_element(window.begin(), window.begin() + k, window.end());
            assert(matrix.kth_smallest(left, right, k) == window[k]);
        }
    }
}

void check_narrow_prefixes()
{
    using I = std::int64_t;
    constexpr I low = std::numeric_limits<I>::min();
    constexpr I high = std::numeric_limits<I>::max();
    // 最初の2種類は合計3個。基準との差が32ビットに収まる場合と、1だけ超える場合を試す。
    for (const I width : {1'431'655'765LL, 1'431'655'766LL})
    {
        std::vector<I> keys(1024, high);
        keys[0] = low;
        keys[2] = keys[4] = low + 1;
        keys[6] = low + width;
        check_value_weights(keys);
    }
    // 最小の2種類で、上限が最大キーと等しい場合も全要素を数える。
    const std::array<I, 2> pair{0, 1};
    const sirkit::WeightedWaveletMatrix<> two(pair, pair);
    assert((two.count_sum_less_equal(0, 2, 1) == std::pair<std::size_t, I>{2, 1}));
    // 同じキーが続いた後、末尾から2番目で初めて別の値が現れる。
    // 最後の値が3種類目なら通常の順位付けに戻る。
    for (const I second : {-1, 1})
    {
        std::vector<I> keys(257, 0);
        keys[keys.size() - 2] = second;
        check_value_weights(keys);
        keys.back() = -second;
        check_value_weights(keys);
    }
    check_value_weights<I>({high, low, high, low, high});
    check_value_weights<std::int8_t, I>({
        -128, 127, 0, 8, -7, -64, 3, -1, -128, 41, 0, 50, -127, 127, -128, 8, -8, 16, 32, 0, 1, -1,
    });
    check_value_weights<I>(std::vector<I>(65, -7));
    check_value_weights<I>({7, -3, 8, -3, 7, 0, -1, 1, high, low});
    check_value_weights<std::uint64_t>({UINT64_MAX, 0, 93, UINT64_MAX - 1, 19, 93, UINT64_MAX});

    // 昇順でキーが連続し、上位ビットの区切りがちょうど1キーずつになる場合。
    std::vector<I> dense(512);
    for (std::size_t i = 0; i < dense.size(); ++i)
    {
        dense[i] = static_cast<I>(i) - 257;
    }
    check_value_weights(dense);
    std::vector<I> ordered(1027);
    for (std::size_t i = 0; i < ordered.size(); ++i)
    {
        ordered[i] = low + static_cast<I>((i / 3) * 17);
    }
    check_value_weights(ordered);
    std::reverse(ordered.begin(), ordered.end());
    check_value_weights(ordered);

    for (const std::size_t distinct : {65536, 65537})
    {
        std::vector<I> keys(65539);
        for (std::size_t i = 0; i < keys.size(); ++i)
        {
            keys[i] = high - static_cast<I>((i * 13) % distinct);
        }
        check_value_weights(keys);
    }
}

void check_packed_prefixes()
{
    using I = std::int64_t;
    using Matrix = sirkit::WeightedWaveletMatrix<I>;
    std::mt19937 rng(9623);
    for (const int distinct : {512, 513, 514, 515, 516, 527})
    {
        // 各キーを3個ずつ含む。完全な16種類のまとまりでは全32ビットが立つ。
        std::vector<I> keys(3 * distinct);
        for (int i = 0; i < 3 * distinct; ++i)
        {
            keys[i] = i / 3;
        }
        std::shuffle(keys.begin(), keys.end(), rng);
        check_value_weights(keys);
        const Matrix matrix(keys, keys);
        // 末尾の不完全なまとまりも、区間内にないキーを含めて全ての境界を試す。
        for (int first = distinct - 17; first < distinct; ++first)
        {
            for (const auto left : {0, 1, 2, 3})
            {
                const auto right = keys.size() - left;
                Matrix::CountSum expected{};
                for (auto i = static_cast<std::size_t>(left); i < right; ++i)
                {
                    if (keys[i] < first)
                    {
                        ++expected.first;
                        expected.second += keys[i];
                    }
                }
                const auto prefix = matrix.partition_prefix_by_key(left, right, [first](I key, const Matrix::CountSum &)
                {
                    return key < first;
                });
                assert(prefix.first_rejected == first && prefix.accepted == expected);
            }
            const auto empty = matrix.partition_prefix_by_key(5, 5, [first](I key, const Matrix::CountSum &)
            {
                return key < first;
            });
            assert(empty.first_rejected == first && empty.accepted == Matrix::CountSum{});
        }
        // 1個だけ4回目を追加すると2ビットの表を使えない。
        keys.push_back(15);
        check_value_weights(keys);
    }
    std::vector<I> wide(513);
    for (int i = 0; i < 513; ++i)
    {
        wide[i] = I{i} << 35;
    }
    std::shuffle(wide.begin(), wide.end(), rng);
    check_value_weights(wide);
}

void check_rank_buckets()
{
    using I = std::int64_t;
    using Matrix = sirkit::WeightedWaveletMatrix<I>;
    // 同じ上位ビットに入る候補が奇数、偶数、0個の境界を調べる。
    for (const int group : {1, 2, 3, 4, 7, 8, 17})
    {
        std::vector<I> sorted(519);
        for (int i = 0; i < 519; ++i)
        {
            sorted[i] = (i / group) * 10000 + i;
        }
        auto keys = sorted;
        const std::vector<I> weights(keys.size(), 1);
        for (int direction = 0; direction < 2; ++direction)
        {
            const Matrix matrix(keys, weights);
            for (std::size_t i = 0; i < keys.size(); ++i)
            {
                assert(matrix.kth_smallest(0, keys.size(), i) == sorted[i]);
                for (const auto x : {sorted[i] - 1, sorted[i], sorted[i] + 5000})
                {
                    const auto a = std::lower_bound(sorted.begin(), sorted.end(), x) - sorted.begin();
                    const auto b = std::upper_bound(sorted.begin(), sorted.end(), x) - sorted.begin();
                    assert(matrix.count_sum_less(0, keys.size(), x) == Matrix::CountSum(a, a));
                    assert(matrix.count_sum_less_equal(0, keys.size(), x) == Matrix::CountSum(b, b));
                }
            }
            std::reverse(keys.begin(), keys.end());
        }
    }
}

void check_regular_keys()
{
    using I = std::int64_t;
    using Matrix = sirkit::WeightedWaveletMatrix<I>;
    // 最小値からの差が符号付き整数に収まらない等差列。端から2番目だけずらす場合も調べる。
    std::vector<I> keys(512);
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        keys[i] = std::bit_cast<I>((std::uint64_t{1} << 63) + (std::uint64_t{i} << 55));
    }
    const std::vector<I> weights(keys.size(), 1);
    for (int shift = 0; shift < 3; ++shift)
    {
        if (shift == 1)
        {
            ++keys[510];
        }
        if (shift == 2)
        {
            ++keys.back();
        }
        const Matrix matrix(keys, weights);
        for (std::size_t i = 1; i < keys.size(); ++i)
        {
            assert(matrix.count_sum_less(0, keys.size(), keys[i]) == Matrix::CountSum(i, i));
            assert(matrix.count_sum_less_equal(0, keys.size(), keys[i] - 1) == Matrix::CountSum(i, i));
        }
    }
}

void check_equal_extremes()
{
    using Key = std::int8_t;
    using Matrix = sirkit::WeightedWaveletMatrix<Key, std::int64_t>;
    // 全値域、端を除いた連続域、1個おきの穴がある場合を同じ照会で調べる。
    std::mt19937 rng(39219);
    for (const int step : {1, 2})
    {
        for (const int trim : {0, 5})
        {
            std::vector<Key> keys;
            for (int x = -128 + trim; x <= 127 - trim; x += step)
            {
                keys.push_back(static_cast<Key>(x));
                keys.push_back(static_cast<Key>(x));
            }
            std::shuffle(keys.begin(), keys.end(), rng);
            std::vector<std::int64_t> weights(keys.size(), 1);
            const Matrix matrix(keys, weights);
            for (int x = -128; x <= 127; ++x)
            {
                const auto key = static_cast<Key>(x);
                const auto count = std::count(keys.begin() + 13, keys.end() - 7, key);
                assert(matrix.count_sum_equal(13, keys.size() - 7, key) == Matrix::CountSum(count, count));
            }
        }
    }
}

void check_ordered_ranks()
{
    using I = std::int64_t;
    // 隣り合う値が同じか異なるかを全列挙する。区間の両端が同じ値の途中でもよい。
    constexpr std::size_t n = 11;
    std::vector<I> keys(n);
    for (unsigned mask = 0; mask < (1U << (n - 1)); ++mask)
    {
        keys[0] = -5;
        for (std::size_t i = 1; i < n; ++i)
        {
            keys[i] = keys[i - 1] + ((mask >> (i - 1)) & 1U);
        }
        for (bool reversed : {false, true})
        {
            if (reversed)
            {
                std::reverse(keys.begin(), keys.end());
            }
            const sirkit::WeightedWaveletMatrix<I> matrix(keys, keys);
            for (std::size_t left = 0; left < n; ++left)
            {
                for (std::size_t right = left + 1; right <= n; ++right)
                {
                    for (std::size_t k = 0; k < right - left; ++k)
                    {
                        const auto index = reversed ? right - 1 - k : left + k;
                        assert(matrix.kth_smallest(left, right, k) == keys[index]);
                    }
                }
            }
        }
    }
    // 完全なブロックと端数にまたがる境界、その直前・直後の重複を確認する。
    for (std::size_t size : {31, 32, 33, 63, 64, 65, 66})
    {
        keys.resize(size);
        for (std::size_t skip = 0; skip <= size; ++skip)
        {
            for (std::size_t i = 0; i < size; ++i)
            {
                keys[i] = static_cast<I>(i - (i > skip));
            }
            for (bool reversed : {false, true})
            {
                if (reversed)
                {
                    std::reverse(keys.begin(), keys.end());
                }
                const sirkit::WeightedWaveletMatrix<I> matrix(keys, keys);
                for (std::size_t k = 0; k < size; ++k)
                {
                    const auto index = reversed ? size - 1 - k : k;
                    assert(matrix.kth_smallest(0, size, k) == keys[index]);
                }
            }
        }
    }
    // 小さいキー集合での探索と、切替点の前後。各キーが2個ずつの列の両端を1個ずつ除く。
    for (const std::size_t kinds : {1, 2, 3, 7, 8, 9, 255, 256, 257})
    {
        using Matrix = sirkit::WeightedWaveletMatrix<I>;
        keys.resize(2 * kinds);
        std::vector<I> weights(keys.size(), 3);
        for (std::size_t i = 0; i < keys.size(); ++i)
        {
            keys[i] = static_cast<I>(i / 2);
        }
        const auto expected = [&](std::size_t accepted)
        {
            const auto end = std::clamp(2 * accepted, std::size_t{1}, keys.size() - 1);
            return Matrix::CountSum{end - 1, static_cast<I>(end - 1) * 3};
        };
        for (bool reversed : {false, true})
        {
            if (reversed)
            {
                std::reverse(keys.begin(), keys.end());
            }
            const Matrix matrix(keys, weights);
            for (std::size_t stop = 0; stop <= kinds; ++stop)
            {
                std::size_t calls = 0;
                const auto result = matrix.partition_prefix_by_key(1, keys.size() - 1, [&](I key, const auto &part)
                {
                    ++calls;
                    assert(part == expected(static_cast<std::size_t>(key) + 1));
                    return key < static_cast<I>(stop);
                });
                assert(calls <= 1 + static_cast<std::size_t>(std::bit_width(kinds - 1)));
                assert(result.accepted == expected(stop));
                assert(result.first_rejected.value_or(static_cast<I>(kinds)) == static_cast<I>(stop));
                assert(result.first_rejected.has_value() == (stop < kinds));
            }
        }
    }
}

void check_short_boundaries()
{
    using Matrix = sirkit::WeightedWaveletMatrix<>;
    using I = std::int64_t;
    // 19段を使う最小の種類数。最大値付近のキーを並べ、照会区間で値が一度折り返すようにする。
    constexpr std::size_t n = (1U << 18) + 1;
    constexpr I high = std::numeric_limits<I>::max();
    constexpr I low = high - static_cast<I>(n) + 1;
    std::vector<I> keys(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        keys[i] = low + static_cast<I>(2 * i % n);
    }
    const Matrix matrix(keys, keys);
    constexpr auto left = n / 2 - 8;
    for (const std::size_t length : {0, 1, 15, 16, 17})
    {
        const auto right = left + length;
        const auto through = [&](I bound)
        {
            std::uint64_t sum = 0;
            std::size_t count = 0;
            for (auto i = left; i < right; ++i)
            {
                if (keys[i] <= bound)
                {
                    sum += static_cast<std::uint64_t>(keys[i]);
                    ++count;
                }
            }
            return Matrix::CountSum{count, std::bit_cast<I>(sum)};
        };
        for (const I bound : {low - 1, low, low + 1, low + 7, low + 12, low + 131071, high - 1, high})
        {
            std::size_t calls = 0;
            const auto prefix = matrix.partition_prefix_by_key(left, right, [&](I key, const Matrix::CountSum &value)
            {
                ++calls;
                assert(value == through(key));
                return key <= bound;
            });
            // 区間に現れないキーも境界になり得る。
            assert(bound == high ? !prefix.first_rejected : prefix.first_rejected == bound + 1);
            assert(prefix.accepted == through(bound));
            assert(calls <= 20);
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
    check_copy_failure();
    check_packed_word_boundaries();
    check_key_prefixes();
    check_large_key_compression();
    check_shared_query_prefix();
    check_short_boundaries();
    check_narrow_prefixes();
    check_packed_prefixes();
    check_rank_buckets();
    check_regular_keys();
    check_equal_extremes();
    check_ordered_ranks();
    using Matrix = sirkit::WeightedWaveletMatrix<>;
    using I = std::int64_t;
    constexpr I kLow = std::numeric_limits<I>::min();
    constexpr I kHigh = std::numeric_limits<I>::max();

    const Matrix empty;
    assert(empty.empty() && empty.size() == 0 && empty.sum(0, 0) == 0);
    assert(empty.count_sum_less(0, 0, kHigh) == Matrix::CountSum{});
    assert(empty.count_sum_less_equal(0, 0, kLow) == Matrix::CountSum{});
    assert(empty.count_sum_equal(0, 0, kLow) == Matrix::CountSum{});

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
    assert((matrix.count_sum_equal(0, 7, kHigh) == Matrix::CountSum{2, 6}));
    assert((matrix.count_sum_equal(0, 7, kLow) == Matrix::CountSum{1, 9}));
    assert(matrix.count_sum_equal(2, 6, -2) == Matrix::CountSum{});
    assert(matrix.kth_smallest(0, 7, 0) == kLow);
    assert(matrix.kth_smallest(0, 7, 2) == 1 && matrix.kth_smallest(0, 7, 3) == 1);
    assert(matrix.kth_smallest(0, 7, 6) == kHigh);

    const std::array<bool, 5> flags{true, false, true, false, false};
    const sirkit::WeightedWaveletMatrix<bool> bits(flags, std::array<I, 5>{1, -3, 5, -1, 9});
    assert((bits.count_sum_equal(0, 5, false) == Matrix::CountSum{3, 5}));
    assert(!bits.kth_smallest(1, 4, 1) && bits.kth_smallest(1, 4, 2));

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
    const sirkit::WeightedWaveletMatrix<I, std::int8_t> constant(equal, std::array<std::int8_t, 4>{100, 100, 100, 100});
    assert(constant.sum(1, 4) == 44 && constant.sum(2, 2) == 0);
    const auto rejected = constant.partition_prefix_by_key(1, 4, [](I key, const auto &prefix)
    {
        assert(key == -7 && prefix.first == 3 && prefix.second == 44);
        return false;
    });
    assert(rejected.first_rejected == -7 && rejected.accepted.first == 0 && rejected.accepted.second == 0);

    const std::array<std::string, 4> labels{"a", "c", "b", "a"};
    const std::array<std::string, 2> equal_labels{"abc", "abc"};
    const sirkit::WeightedWaveletMatrix<std::string, I> equal_strings(equal_labels, std::array<I, 2>{4, -1});
    assert(equal_strings.count_sum_less_equal(1, 2, "abc") == (std::pair<std::size_t, I>{1, -1}));
    const std::array<PairWeight, 4> pairs{{{1, 50}, {2, -2}, {3, 10}, {4, 20}}};
    const sirkit::WeightedWaveletMatrix<std::string, PairWeight> custom(labels, pairs);
    assert((custom.sum(0, 4) == PairWeight{10, 78}));
    assert(custom.sum(2, 2) == PairWeight{});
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
    assert((custom.count_sum_equal(0, 4, "a") == std::pair<std::size_t, PairWeight>{2, {5, 70}}));
    assert(custom.kth_smallest(1, 4, 1) == "b");
    try
    {
        (void)custom.partition_prefix_by_key(0, 4, [](const std::string &, const auto &) -> bool
        {
            throw std::runtime_error("predicate");
        });
        assert(false);
    }
    catch (const std::runtime_error &)
    {
        assert((custom.sum(0, 4) == PairWeight{10, 78}));
    }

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
            assert((candidate.count_sum_equal(left, right, hi) ==
                    Matrix::CountSum{at_most.first - less.first, at_most.second - less.second}));
            if (left < right && step % 17 == 0)
            {
                std::vector<I> window(ordered_keys.begin() + left, ordered_keys.begin() + right);
                std::sort(window.begin(), window.end());
                const auto k = (step / 17) % window.size();
                assert(candidate.kth_smallest(left, right, k) == window[k]);
            }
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
    const auto out_of_range = [&](auto operation)
    {
        try
        {
            operation();
            assert(false);
        }
        catch (const std::out_of_range &)
        {
            assert(matrix.size() == 7 && matrix.sum(0, 7) == 12);
        }
    };
    for (const auto &[left, right] : {std::pair{3, 1}, std::pair{0, 8}})
    {
        out_of_range([&] { (void)matrix.sum(left, right); });
        out_of_range([&] { (void)matrix.count_sum_less(left, right, 2); });
        out_of_range([&] { (void)matrix.count_sum_less_equal(left, right, 2); });
        out_of_range([&] { (void)matrix.count_sum_equal(left, right, 2); });
        out_of_range([&] { (void)matrix.count_sum(left, right, 2, 1); });
        out_of_range([&] { (void)matrix.kth_smallest(left, right, 0); });
        out_of_range([&]
        {
            (void)matrix.partition_prefix_by_key(left, right, [](I, const Matrix::CountSum &) { return true; });
        });
    }
    out_of_range([&] { (void)matrix.kth_smallest(3, 3, 0); });
    out_of_range([&] { (void)matrix.kth_smallest(2, 4, 2); });
    out_of_range([&] { (void)matrix.kth_smallest(0, 7, std::numeric_limits<std::size_t>::max()); });
#endif
}
