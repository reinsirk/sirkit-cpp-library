// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_STATIC_RANGE_LIS_DEFINED
#include "../../../Algorithm/Static_Range_LIS.cpp"
#endif
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>

namespace
{
template <class Symbol>
void compare(const std::vector<Symbol> &sequence)
{
    const sirkit::StaticRangeLIS lis(sequence);
    std::vector<std::pair<std::size_t, std::size_t>> ranges;
    std::vector<std::size_t> expected;
    for (std::size_t left = 0; left <= sequence.size(); ++left)
    {
        std::vector<Symbol> tails;
        assert(lis.length(left, left) == 0);
        ranges.emplace_back(left, left);
        expected.push_back(0);
        for (std::size_t right = left; right < sequence.size(); ++right)
        {
            const auto where = std::ranges::lower_bound(tails, sequence[right]);
            if (where == tails.end())
            {
                tails.push_back(sequence[right]);
            }
            else
            {
                *where = sequence[right];
            }
            assert(lis.length(left, right + 1) == tails.size());
            ranges.emplace_back(left, right + 1);
            expected.push_back(tails.size());
        }
    }
    std::ranges::reverse(ranges);
    std::ranges::reverse(expected);
    assert(sirkit::static_range_lis_lengths(sequence, ranges) == expected);
}

#ifndef SKIP_RUNTIME_CHECKS
void expect_invalid(const sirkit::StaticRangeLIS &lis, std::size_t left, std::size_t right)
{
    bool threw = false;
    try
    {
        (void)lis.length(left, right);
    }
    catch (const std::out_of_range &)
    {
        threw = true;
    }
    assert(threw);
}
#endif

void check_index_widths()
{
    const std::array<std::size_t, 10> permutation{3, 4, 2, 1, 0, 6, 5, 9, 8, 7};
    assert(sirkit::detail::StaticLisDeficits(permutation, 0) ==
           sirkit::detail::StaticLisDeficits(permutation));
    try
    {
        (void)sirkit::detail::StaticLisWorkspaceSize(std::numeric_limits<std::size_t>::max() / 41 + 1);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
}

void check_unit_product()
{
    using Perm = std::vector<std::size_t>;
    constexpr auto limit = sirkit::detail::kLisSmallProduct;
    std::mt19937 rng(723);
    for (std::size_t n : {limit - 1, limit, limit + 1})
    {
        Perm id(n), out(n), work(12 * n);
        std::iota(id.begin(), id.end(), 0);
        auto a = id, b = id;
        std::shuffle(a.begin(), a.end(), rng);
        std::reverse(b.begin(), b.end());
        sirkit::detail::StaticLisUnitProduct<std::size_t>(id, a, out, work);
        assert(out == a);
        sirkit::detail::StaticLisUnitProduct<std::size_t>(a, id, out, work);
        assert(out == a);
        sirkit::detail::StaticLisUnitProduct<std::size_t>(a, b, out, work);
        assert(out == b);

        // 境界の両側で、順列から復元した行列の素朴な min-plus 積と照合する。
        std::shuffle(b.begin(), b.end(), rng);
        sirkit::detail::StaticLisUnitProduct<std::size_t>(a, b, out, work);
        const auto matrix = [n](const Perm &p)
        {
            std::vector<Perm> d(n + 1, Perm(n + 1));
            for (auto i = n; i != 0; --i)
            {
                for (std::size_t j = 0; j <= n; ++j)
                {
                    d[i - 1][j] = d[i][j] + (p[i - 1] < j);
                }
            }
            return d;
        };
        const auto x = matrix(a), y = matrix(b), z = matrix(out);
        for (std::size_t i = 0; i <= n; ++i)
        {
            for (std::size_t j = 0; j <= n; ++j)
            {
                auto best = n;
                for (std::size_t k = 0; k <= n; ++k)
                {
                    best = std::min(best, x[i][k] + y[k][j]);
                }
                assert(z[i][j] == best);
            }
        }
    }
}
} // namespace

int main()
{
    check_unit_product();
    check_index_widths();
    assert(sirkit::static_range_lis_lengths(std::array{1, 2}, {}).empty());
    for (std::size_t size = 0; size <= 7; ++size)
    {
        std::vector<int> permutation(size);
        std::iota(permutation.begin(), permutation.end(), 0);
        do
        {
            compare(permutation);
        } while (std::ranges::next_permutation(permutation).found);
    }

    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    compare(std::vector<std::int64_t>{minimum, maximum, minimum, 0, -1, maximum, -1, 0});
    compare(std::vector<std::uint64_t>{std::numeric_limits<std::uint64_t>::max(), 0, 1, 1, 0, 2});

    std::mt19937 random(181382);
    for (int trial = 0; trial < 800; ++trial)
    {
        std::vector<int> sequence(random() % 65);
        const int symbols = trial % 2 == 0 ? 5 : 1000;
        for (auto &value : sequence)
        {
            value = static_cast<int>(random() % symbols) - symbols / 2;
        }
        compare(sequence);
    }

#ifndef SKIP_RUNTIME_CHECKS
    const sirkit::StaticRangeLIS lis(std::array{1, 2, 3});
    expect_invalid(lis, 2, 1);
    expect_invalid(lis, 0, 4);
    for (const std::pair<std::size_t, std::size_t> query : {std::pair<std::size_t, std::size_t>{2, 1}, {0, 4}})
    {
        try
        {
            static_cast<void>(sirkit::static_range_lis_lengths(std::array{1, 2, 3}, std::array{query}));
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
#endif

    std::vector<std::size_t> shuffled(4099);
    std::iota(shuffled.begin(), shuffled.end(), std::size_t{0});
    std::shuffle(shuffled.begin(), shuffled.end(), random);
    const sirkit::StaticRangeLIS shuffled_lis(shuffled);
    assert(sirkit::detail::StaticLisDeficits(shuffled, 0) == sirkit::detail::StaticLisDeficits(shuffled));
    std::vector<std::pair<std::size_t, std::size_t>> ranges{{0, 0}, {64, 64}, {0, shuffled.size()}};
    for (int query = 0; query < 220; ++query)
    {
        const auto l = random() % shuffled.size();
        const auto r = l + random() % (shuffled.size() - l + 1);
        ranges.emplace_back(l, r);
    }
    const auto answers = sirkit::static_range_lis_lengths(shuffled, ranges);
    for (std::size_t i = 0; i < ranges.size(); ++i)
    {
        const auto [left, right] = ranges[i];
        std::vector<std::size_t> tails;
        for (auto at = left; at < right; ++at)
        {
            const auto position = std::ranges::lower_bound(tails, shuffled[at]);
            if (position == tails.end())
            {
                tails.push_back(shuffled[at]);
            }
            else
            {
                *position = shuffled[at];
            }
        }
        assert(answers[i] == tails.size() && shuffled_lis.length(left, right) == tails.size());
    }

    // 各ブロック内は減少、ブロック間は増加。区間に触れるブロック数がLIS長。
    constexpr std::size_t kMaxSize = 100'000, kBlock = 25;
    std::vector<std::size_t> sequence(kMaxSize);
    for (std::size_t i = 0; i < sequence.size(); ++i)
    {
        sequence[i] = i / kBlock * kBlock + (kBlock - 1 - i % kBlock);
    }
    const sirkit::StaticRangeLIS large(sequence);
    for (int query = 0; query < 100'000; ++query)
    {
        const auto l = random() % (kMaxSize + 1), r = l + random() % (kMaxSize + 1 - l);
        const auto answer = r == l ? 0 : (r - 1) / kBlock - l / kBlock + 1;
        assert(large.length(l, r) == answer);
    }
}
