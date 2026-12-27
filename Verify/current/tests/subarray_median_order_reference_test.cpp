// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Subarray_Median_Order.cpp"

#include <array>
#include <cassert>
#include <compare>
#include <iterator>
#include <list>
#include <numeric>
#include <random>
#include <span>
#include <type_traits>
#include <string>

static std::vector<int> medians(const std::vector<int> &values, sirkit::SubarrayMedianSide side,
                                std::size_t low = 1, std::size_t high = SIZE_MAX)
{
    std::vector<int> answer;
    for (std::size_t left = 0; left < values.size(); ++left)
    {
        for (std::size_t right = left + 1; right <= values.size(); ++right)
        {
            if (right - left < low || right - left > high)
            {
                continue;
            }
            std::vector<int> window(values.begin() + left, values.begin() + right);
            std::sort(window.begin(), window.end());
            const auto index = side == sirkit::SubarrayMedianSide::upper ? window.size() / 2 : (window.size() - 1) / 2;
            answer.push_back(window[index]);
        }
    }
    std::sort(answer.begin(), answer.end());
    return answer;
}

// 右端を進めるたびに、独立なFenwick木に有効な左端を追加・削除する。
static std::uint64_t reference_count(const std::vector<int> &a, int x, int low, int high, sirkit::SubarrayMedianSide side,
                                     bool strict = false)
{
    const int n = static_cast<int>(a.size());
    std::vector<int> prefix(n + 1, n + 1);
    std::vector<int> tree(2 * n + 2);
    auto add = [&](int i, int delta)
    {
        for (; i <= 2 * n + 1; i += i & -i)
        {
            tree[i] += delta;
        }
    };
    std::uint64_t result = 0;
    for (int r = 1; r <= n; ++r)
    {
        const bool large = strict ? a[r - 1] > x : a[r - 1] >= x;
        prefix[r] = prefix[r - 1] + (large ? 1 : -1);
        if (r >= low)
        {
            add(prefix[r - low], 1);
        }
        if (r > high)
        {
            add(prefix[r - high - 1], -1);
        }
        for (int p = prefix[r] - (side == sirkit::SubarrayMedianSide::lower); p; p &= p - 1)
        {
            result += tree[p];
        }
    }
    return result;
}

static void verify_position(const std::vector<int> &a, int low, int high, sirkit::SubarrayMedianSide side)
{
    const auto total = std::uint64_t(high - low + 1) * (2 * a.size() + 2 - low - high) / 2;
    const auto rank = total / 2 + 1;
    const std::span<const int> view(a);
    auto result = sirkit::kth_subarray_median(view, rank, low, high, side);
    assert(result && std::ranges::find(a, *result) != a.end());
    const auto x = *result;
    const auto pass = reference_count(a, x, low, high, side);
    assert(pass >= total - rank + 1);
    assert(reference_count(a, x, low, high, side, true) < total - rank + 1);
    assert(sirkit::count_subarray_medians_at_least(view, x, low, high, side) == pass);
}

static void verify_bands()
{
    using Side = sirkit::SubarrayMedianSide;
    // 長さごとに全区間を実際に切り出す。空の共通部分と片側だけ外れた指定も確認する。
    std::vector<int> a;
    for (int size = 0, cases = 1; size <= 6; ++size, cases *= 3)
    {
        a.resize(size);
        for (int code = 0; code < cases; ++code)
        {
            int x = code;
            for (int &v : a)
            {
                v = x % 3 - 1;
                x /= 3;
            }
            for (auto side : {Side::upper, Side::lower})
            {
                for (int low = 0; low <= size + 1; ++low)
                {
                    for (int high = 0; high <= size + 1; ++high)
                    {
                        const auto expected = medians(a, side, low, high);
                        for (int threshold = -2; threshold <= 2; ++threshold)
                        {
                            const auto from = std::lower_bound(expected.begin(), expected.end(), threshold);
                            assert(sirkit::count_subarray_medians_at_least(a, threshold, low, high, side) ==
                                   static_cast<std::uint64_t>(expected.end() - from));
                        }
                        for (std::size_t rank = 0; rank <= expected.size() + 1; ++rank)
                        {
                            const auto answer = sirkit::kth_subarray_median(a, rank, low, high, side);
                            if (rank == 0 || rank > expected.size())
                            {
                                assert(!answer);
                            }
                            else
                            {
                                assert(answer == expected[rank - 1]);
                            }
                        }
                    }
                }
            }
        }
    }
}

struct Key
{
    int value;
    explicit Key(int v)
        : value(v)
    {
    }
    Key(const Key &) = default;
    Key(Key &&) = default;
    Key &operator=(const Key &) = delete;
    Key &operator=(Key &&) = default;
    auto operator<=>(const Key &) const = default;
};

static void verify_types()
{
    using Side = sirkit::SubarrayMedianSide;
    const std::list<std::string> letters{"z", "a", "m", "q", "b"};
    const auto range = std::ranges::subrange(std::counted_iterator(letters.begin(), 5), std::default_sentinel);
    assert(sirkit::count_subarray_medians_at_least(range, "q", 2, 3) == 3);
    assert(sirkit::kth_subarray_median(range, 5, 2, 3) == "q");
    assert(sirkit::kth_subarray_median(range, 1) == "a");
    const std::list<int> descending{9, 8, 7, 6, 5};
    assert(sirkit::kth_subarray_median(descending, 2, 3, 3, Side::lower) == 7);

    std::vector<int> row;
    std::vector<Key> keys;
    std::vector<bool> bits;
    for (int i = 0; i < 37; ++i)
    {
        int value = i * 19 % 37;
        row.push_back(value);
        keys.emplace_back(value);
        bits.push_back(value % 2 != 0);
    }
    for (auto side : {Side::upper, Side::lower})
    {
        const auto expected = medians(row, side, 5, 11);
        for (std::size_t i = 0; i < expected.size(); ++i)
        {
            assert(sirkit::kth_subarray_median(keys, i + 1, 5, 11, side) == Key(expected[i]));
        }
        const std::vector<int> as_int(bits.begin(), bits.end());
        const auto expected_bits = medians(as_int, side);
        assert(sirkit::kth_subarray_median(bits, 350, side) == (expected_bits[349] != 0));
        for (std::size_t i = 0; i < row.size(); ++i)
        {
            assert(keys[i].value == row[i]);
        }
    }
}

template <class T>
static void verify_integral_keys()
{
    // 32・64ビットの境界をまたぐ値を、順序だけを残した小さい整数と照合する。
    using Side = sirkit::SubarrayMedianSide;
    constexpr T first = std::numeric_limits<T>::lowest();
    constexpr T last = std::numeric_limits<T>::max();
    constexpr T middle = std::is_signed_v<T> ? T{0} : T(last / 2 + 1);
    constexpr std::array<T, 7> keys{first, T(first + 1), T(middle - 1), middle, T(middle + 1), T(last - 1), last};
    std::mt19937 rng(970451);
    for (int n : {63, 64, 65, 87, 2048, 2055, 4097, 10007})
    {
        std::vector<int> order(n);
        std::vector<T> values(n);
        for (int i = 0; i < n; ++i)
        {
            order[i] = rng() % keys.size();
            values[i] = keys[order[i]];
        }
        for (auto side : {Side::upper, Side::lower})
        {
            const auto total = static_cast<std::uint64_t>(n) * (n + 1) / 2;
            const auto wanted = total / 2 + 1;
            int best = 0;
            for (int i = 0; i < static_cast<int>(keys.size()); ++i)
            {
                const auto expected = reference_count(order, i, 1, n, side);
                assert(sirkit::count_subarray_medians_at_least(values, keys[i], side) == expected);
                if (expected >= wanted)
                {
                    best = i;
                }
            }
            assert(sirkit::kth_subarray_median(values, total - wanted + 1, side) == keys[best]);
        }
        // 一方向の長い区間を終えた直後に折り返す場合と、最後だけ外れる場合。
        for (int index : {8, n / 2, n - 9, n - 1})
        {
            std::fill(order.begin(), order.end(), 1);
            std::fill(values.begin(), values.end(), last);
            order[index] = 0;
            values[index] = first;
            for (auto side : {Side::upper, Side::lower})
            {
                assert(sirkit::count_subarray_medians_at_least(values, middle, side) == reference_count(order, 1, 1, n, side));
            }
        }
    }
}

static void verify_steps()
{
    using Side = sirkit::SubarrayMedianSide;
    // 8歩の全パターン。前後にすでに訪れた高さがあり、末尾が0..7歩余る。
    for (unsigned mask = 0; mask < 256; ++mask)
    {
        std::vector<int> values(64 + mask % 8);
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            values[i] = ((i / 8) % 2 == 0) ^ ((mask >> (i % 8)) & 1);
        }
        for (auto side : {Side::upper, Side::lower})
        {
            assert(sirkit::count_subarray_medians_at_least(values, 1, side) ==
                   reference_count(values, 1, 1, static_cast<int>(values.size()), side));
        }
    }

    // バッチの最後が端数になる場合は、直前の範囲の外にも頻度を読み書きする。
    std::mt19937 rng(107101);
    for (int n : {63, 64, 65, 2047, 2048, 2049, 2055, 2056, 4097, 8199, 100000})
    {
        std::vector<int> row(n);
        for (auto &x : row)
        {
            x = static_cast<int>(rng() % 1000000000);
        }
        row[0] = std::numeric_limits<int>::lowest();
        row[1] = std::numeric_limits<int>::max();
        for (auto side : {Side::upper, Side::lower})
        {
            for (int threshold : {row[0], row[1], 500000000})
            {
                assert(sirkit::count_subarray_medians_at_least(row, threshold, side) ==
                       reference_count(row, threshold, 1, n, side));
            }
            verify_position(row, 1, n, side);
            verify_position(row, 2, n / 2, side);
            verify_position(row, n - 2, n - 2, side);
        }
        for (auto &x : row)
        {
            x = 0;
        }
        const auto total = static_cast<std::uint64_t>(n) * (n + 1) / 2;
        assert(sirkit::count_subarray_medians_at_least(row, 0) == total);
        assert(sirkit::count_subarray_medians_at_least(row, 1) == 0);
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
    using Search = sirkit::detail::MedianSearch<std::vector<int>>;
    assert(!Search::use_avx2(63, true));
    assert(Search::use_avx2(64, true));
    assert(!Search::use_avx2(64, false));
    assert(!Search::use_avx2(std::numeric_limits<std::uint32_t>::max(), true));
#endif
}

static void verify_skew()
{
    // 等間隔に取った9個が毎回最小になる入力。
    for (int n : {18, 26, 257, 20000})
    {
        std::vector<int> row(n), active(n);
        std::iota(row.begin(), row.end(), 1000);
        std::iota(active.begin(), active.end(), 0);
        for (int k = 0; k < 40 && active.size() > 16; ++k)
        {
            const std::size_t step = (active.size() - 1) / 8;
            for (int j = 0; j < 8; ++j)
            {
                row[active[step * j]] = k;
            }
            row[active.back()] = k;
            std::erase_if(active, [&](int i)
                          {
                              return row[i] == k;
                          });
        }
        for (int direction = 0; direction < 2; ++direction)
        {
            for (auto side : {sirkit::SubarrayMedianSide::upper, sirkit::SubarrayMedianSide::lower})
            {
                verify_position(row, 1, n, side);
                verify_position(row, n / 2, n, side);
            }
            for (auto &x : row)
            {
                x = -x;
            }
        }
    }
}

static void verify_capacity()
{
    constexpr auto max_n = std::uint64_t{UINT32_MAX};
    const auto too_large = std::views::iota(std::uint64_t{0}, max_n + 1);
    bool threw = false;
    try
    {
        (void)sirkit::kth_subarray_median(too_large, 0);
    }
    catch (const std::length_error &)
    {
        threw = true;
    }
    assert(threw);

    if constexpr (sizeof(std::size_t) >= 8)
    {
        // 実際には確保せず、最大長の単調列の総数と中央位置の累積個数を検査する。
        using Side = sirkit::SubarrayMedianSide;
        const auto values = std::views::iota(std::uint64_t{0}, max_n);
        using Search = sirkit::detail::MedianSearch<decltype(values)>;
        const Search all(values, 1, static_cast<std::size_t>(max_n), Side::upper);
        const auto middle = max_n / 2;
        assert(all.total() == max_n * (max_n + 1) / 2);
        assert(all.sorted_rank(middle * middle) == middle - 1);
        assert(all.sorted_rank(middle * middle + 1) == middle);
        assert(all.sorted_rank(all.total()) == max_n - 1);
        const Search whole(values, static_cast<std::size_t>(max_n), static_cast<std::size_t>(max_n), Side::lower);
        assert(whole.total() == 1 && whole.sorted_rank(1) == middle);
    }
}

int main()
{
    verify_bands();
    verify_integral_keys<std::int32_t>();
    verify_integral_keys<std::int64_t>();
    verify_integral_keys<std::uint32_t>();
    verify_integral_keys<std::uint64_t>();
    verify_types();
    verify_steps();
    verify_skew();
    verify_capacity();
    using sirkit::SubarrayMedianSide;
    const std::array values{10, 30, 20};
    assert(sirkit::count_subarray_medians_at_least(values, 30) == 3);
    assert(sirkit::count_subarray_medians_at_least(values, 30, SubarrayMedianSide::lower) == 1);
    assert(sirkit::kth_subarray_median(values, 4) == 30);
    assert(sirkit::kth_subarray_median(values, 4, SubarrayMedianSide::lower) == 20);
    assert(!sirkit::kth_subarray_median(values, 0) && !sirkit::kth_subarray_median(values, 7));

    const std::vector<int> empty;
    assert(sirkit::count_subarray_medians_at_least(empty, 0) == 0);
    assert(!sirkit::kth_subarray_median(empty, 1));
    const std::vector<int> equal(100000, 8);
    assert(sirkit::count_subarray_medians_at_least(equal, 8) == UINT64_C(5000050000));
    assert(sirkit::count_subarray_medians_at_least(equal, 9) == 0);
    assert(sirkit::kth_subarray_median(equal, UINT64_C(5000050000)) == 8);
    assert(!sirkit::kth_subarray_median(equal, UINT64_C(5000050001)));

    const std::list<std::string> letters{"bbb", "aaa"};
    assert(sirkit::kth_subarray_median(letters, 2) == "bbb");
    const std::vector<bool> bits{0, 1, 0};
    assert(sirkit::count_subarray_medians_at_least(bits, true) == 3);
    assert(sirkit::kth_subarray_median(bits, 4) == true);
    assert(sirkit::kth_subarray_median(bits, 4, SubarrayMedianSide::lower) == false);

    constexpr auto kMax = std::numeric_limits<std::size_t>::max();
    const std::array oversized{std::pair{static_cast<std::size_t>(UINT64_C(1) << 32), kMax},
                               std::pair{std::size_t{0}, std::size_t{0}}, std::pair{std::size_t{3}, std::size_t{4}}};
    for (const auto &[n, storage] : oversized)
    {
        bool threw = false;
        try
        {
            (void)sirkit::detail::SubarrayMedianStorage(n, storage);
        }
        catch (const std::length_error &)
        {
            threw = true;
        }
        assert(threw);
    }

    // 重複する中央値も位置で数える。単調列の両方向と、その途中で順序が崩れる列。
    for (auto row : {std::vector{1, 1, 2, 3, 3, 3, 4, 5}, std::vector{1, 2, 3, 4, 5, 0, 6}})
    {
        for (int direction = 0; direction < 2; ++direction)
        {
            std::reverse(row.begin(), row.end());
            for (const auto side : {SubarrayMedianSide::lower, SubarrayMedianSide::upper})
            {
                const auto expected = medians(row, side);
                for (std::size_t i = 0; i < expected.size(); ++i)
                {
                    assert(sirkit::kth_subarray_median(row, i + 1, side) == expected[i]);
                }
            }
        }
    }
    // 同じ向きが続く区間、混在する区間、端数の境界を独立な区間和と照合する。
    for (int length : {15, 16, 17, 255, 256, 257, 305, 513})
    {
        std::vector<std::int16_t> row(length);
        for (int i = 0; i < length; ++i)
        {
            row[i] = i < 16 ? 0 : i < 32 ? 1
                                         : i % 2;
        }
        std::uint64_t upper = 0, lower = 0;
        for (int i = 0; i < length; ++i)
        {
            int sum = 0;
            for (int j = i; j < length; ++j)
            {
                sum += row[j] ? 1 : -1;
                upper += sum >= 0;
                lower += sum > 0;
            }
        }
        assert(sirkit::count_subarray_medians_at_least(row, 1) == upper);
        assert(sirkit::count_subarray_medians_at_least(row, 1, SubarrayMedianSide::lower) == lower);
    }

    std::mt19937 rng(65349);
    for (int test = 0; test < 900; ++test)
    {
        std::vector<int> row(rng() % 12);
        for (auto &value : row)
        {
            value = static_cast<int>(rng() % 13) - 6;
        }
        for (const auto side : {SubarrayMedianSide::lower, SubarrayMedianSide::upper})
        {
            const auto expected = medians(row, side);
            for (std::size_t rank = 1; rank <= expected.size(); ++rank)
            {
                assert(sirkit::kth_subarray_median(row, rank, side) == expected[rank - 1]);
            }
            for (int threshold = -7; threshold <= 7; ++threshold)
            {
                const auto from = std::lower_bound(expected.begin(), expected.end(), threshold);
                assert(sirkit::count_subarray_medians_at_least(row, threshold, side) ==
                       static_cast<std::uint64_t>(expected.end() - from));
            }
        }
    }
}
