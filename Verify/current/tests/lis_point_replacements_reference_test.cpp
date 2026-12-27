// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/LIS_Point_Replacements.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <limits>
#include <numeric>
#include <random>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
using sirkit::lis_point_replacement_lengths;
using Edits = std::vector<std::pair<int, int>>;
using Lengths = std::vector<std::size_t>;

template <class Exception, class Operation>
void must_throw(Operation operation)
{
    bool caught = false;
    try
    {
        operation();
    }
    catch (const Exception &)
    {
        caught = true;
    }
    assert(caught);
}

// 符号の異なる 64 ビット整数を、負の数とそれ以外に分けて辞書順で比較する。
using Key = std::pair<bool, std::uint64_t>;

Key key(auto x)
{
    if constexpr (std::is_signed_v<decltype(x)>)
    {
        return {x >= 0, static_cast<std::uint64_t>(x)};
    }
    return {true, static_cast<std::uint64_t>(x)};
}

// 実際に 1 要素ずつ書き換え、最後に選ぶ位置を固定した二次時間の DP で毎回求め直す。
template <bool Strict>
Lengths reference(const auto &values, const auto &edits)
{
    const auto n = std::ranges::size(values);
    std::vector<Key> a;
    for (const auto &x : values)
    {
        a.push_back(key(x));
    }
    Lengths result, dp(n);
    for (const auto &[pos, x] : edits)
    {
        const auto saved = std::exchange(a[pos], key(x));
        std::size_t length = 0;
        for (std::size_t j = 0; j < n; ++j)
        {
            dp[j] = 1;
            for (std::size_t i = 0; i < j; ++i)
            {
                if (Strict ? a[i] < a[j] : a[i] <= a[j])
                {
                    dp[j] = std::max(dp[j], dp[i] + 1);
                }
            }
            length = std::max(length, dp[j]);
        }
        result.push_back(length);
        a[pos] = saved;
    }
    return result;
}

void check(const auto &a, const auto &edits)
{
    assert(lis_point_replacement_lengths(a, edits) == reference<true>(a, edits));
    assert(lis_point_replacement_lengths<false>(a, edits) == reference<false>(a, edits));
}

void check_boundaries()
{
    check(std::vector<int>{}, Edits{});
    check(std::array{1, 2, 3}, Edits{});
    check(std::array{1}, Edits{{0, 1}, {0, 0}, {0, 2}});
    check(std::array{1, 3, 2, 5}, Edits{{2, 4}, {0, 6}, {2, 2}, {1, 2}});
    check(std::array{3, 2, 2, 4}, Edits{{0, 0}, {1, 4}, {2, 3}, {3, 3}});
    check(std::array{4, 5, 3, 6, 7}, Edits{{0, 0}, {1, 5}, {2, 6}, {3, 4}, {4, 7}});
    // 末尾の 0 は元の最長増加部分列には入らないが、中央を -1 にすれば使える。
    check(std::array{0, 1, 0}, Edits{{1, -1}, {1, 0}});
    check(std::array{1, 1, 0}, Edits{{1, -1}, {1, 0}});
    const std::array a{2, 0, 3, 4};
    const Edits requests{{3, 5}, {0, 4}, {0, 4}, {1, -1}};
    assert((sirkit::detail::lis_replacement_batch<true, std::size_t>(a, requests, a.size(), requests.size()) ==
            reference<true>(a, requests)));
    const auto large = std::vector<std::size_t>().max_size() + 1;
    const auto too_many = std::views::iota(std::size_t{}, large);
    must_throw<std::length_error>([&]
                                  {
                                      lis_point_replacement_lengths(too_many, Edits{{0, 1}});
                                  });
    const auto too_many_edits = too_many | std::views::transform([](auto i)
                                                                 {
                                                                     return std::pair{i, 0};
                                                                 });
    must_throw<std::length_error>([&]
                                  {
                                      lis_point_replacement_lengths(std::array{1}, too_many_edits);
                                  });
#ifndef SKIP_RUNTIME_CHECKS
    must_throw<std::out_of_range>([]
                                  {
                                      lis_point_replacement_lengths(std::vector<int>{}, Edits{{0, 1}});
                                  });
    for (int bad : {-1, 4, std::numeric_limits<int>::min()})
    {
        for (const auto &a : {std::array{1, 2, 3, 4}, std::array{4, 3, 1, 2}, std::array{1, 1, 1, 1}})
        {
            must_throw<std::out_of_range>([&]
                                          {
                                              lis_point_replacement_lengths(a, Edits{{0, 0}, {1, 1}, {2, 2}, {bad, 3}});
                                          });
        }
    }
    must_throw<std::out_of_range>([]
                                  {
                                      const std::array edits{std::pair{std::numeric_limits<std::uint64_t>::max(), 0}};
                                      lis_point_replacement_lengths<false>(std::array{2, 1}, edits);
                                  });
#endif
}

void check_types()
{
    using I = std::int64_t;
    using U = std::uint64_t;
    constexpr I kLo = std::numeric_limits<I>::min(), kHi = std::numeric_limits<I>::max();
    constexpr U kLimit = std::numeric_limits<U>::max();
    const std::array<I, 5> limits{kHi, kLo, 1, 0, kHi};
    const std::pair<int, I> direct[] = {{0, kLo}, {1, kLo}, {2, kLo + 1}, {3, kHi}, {4, 1}};
    check(limits, direct);
    const std::array<U, 4> high{0, kLimit, 1, 3};
    const std::pair<int, U> at_limit[] = {{0, kLimit}, {1, 1}, {2, 0}, {3, 2}};
    check(high, at_limit);
    const std::deque<I> a{kLo, -1, 0, -1, kHi, 2, 2, kLo + 1};
    const std::pair<unsigned, U> edits[] = {{7, kLimit}, {3, 0}, {2, kLimit}, {5, U(kHi) + 1}, {4, kHi}};
    check(a, edits);
    const U b[] = {0, kLimit, U(kHi) + 1, 2, 3, 4, kLimit};
    const std::pair<char, I> other[] = {{0, kLo}, {2, -1}, {2, kHi}, {3, kLo + 1}, {5, -1}, {6, kHi}};
    check(std::span{b}, std::span{other});
    const std::array<unsigned char, 5> bytes{0, 255, 1, 2, 254};
    check(bytes, Edits{{0, -1}, {1, 0}, {1, 256}, {2, 256}, {4, 256}});
    const auto positions = std::views::iota(0, 8);
    const auto values = positions | std::views::transform([](int i)
                                                          {
                                                              return 5 * i % 8;
                                                          });
    const auto updates = positions | std::views::transform([](int i)
                                                           {
                                                               return std::pair{i, i - 1};
                                                           });
    check(values, updates);
    const auto saved = lis_point_replacement_lengths(std::array{1, 3, 2, 5}, Edits{{2, 4}, {0, 6}, {2, 2}, {1, 2}});
    assert((saved == Lengths{4, 2, 3, 3}));
}

void exhaustive()
{
    int words = 1;
    for (int n = 1; n <= 7; ++n)
    {
        words *= 3;
        Edits edits;
        for (int pos = 0; pos < n; ++pos)
        {
            for (int x = 0; x <= 4; ++x)
            {
                edits.emplace_back(pos, x);
            }
        }
        for (int word = 0; word < words; ++word)
        {
            std::vector<int> a(n);
            int code = word;
            for (int &x : a)
            {
                x = code % 3 + 1;
                code /= 3;
            }
            const auto strict = reference<true>(a, edits);
            assert(lis_point_replacement_lengths(a, edits) == strict);
            assert(lis_point_replacement_lengths<false>(a, edits) == reference<false>(a, edits));
            // ABC360 G で使う n 候補と、各位置に 0..4 を入れたすべての候補を照合する。
            Edits possible{{0, 0}};
            for (int i = 1; i < n; ++i)
            {
                possible.emplace_back(i, a[i - 1] + 1);
            }
            assert(std::ranges::max(lis_point_replacement_lengths(a, possible)) == std::ranges::max(strict));
        }
    }
}

void random_cases()
{
    std::mt19937 random(3602026);
    for (int t = 0; t < 180; ++t)
    {
        const int n = 2 + random() % 50;
        const int q = 1 + random() % 70;
        const int range = t % 2 ? 7 : 1000000;
        std::vector<int> a(n);
        for (auto &x : a)
        {
            x = static_cast<int>(random() % range) - range / 2;
        }
        Edits edits;
        for (int id = 0; id < q; ++id)
        {
            const int pos = t % 5 ? random() % n : n / 2;
            const int x = id % 4 ? static_cast<int>(random() % range) - range / 2 : a[pos];
            edits.emplace_back(pos, x);
        }
        if (t % 3 == 0)
        {
            std::ranges::sort(edits);
        }
        const auto original = a;
        const auto requests = edits;
        check(a, edits);
        assert(a == original && edits == requests);
        Edits direct;
        for (int i = 0; i < n; ++i)
        {
            const int x = i && random() % 2 ? a[i - 1] + 1 : a[random() % n];
            direct.emplace_back(i, x);
        }
        check(a, direct);
    }
}

void long_sequence()
{
    constexpr int kN = 200000;
    std::vector<int> a(kN);
    std::iota(a.begin(), a.end(), 1);
    Edits edits;
    for (int i = kN - 1; i >= 0; --i)
    {
        edits.emplace_back(i, 0);
    }
    auto result = lis_point_replacement_lengths(a, edits);
    assert(result.back() == kN);
    assert(std::count(result.begin(), result.end(), kN - 1) == kN - 1);
    a.back() = a.front();
    edits = {{kN - 1, kN}, {kN - 2, 0}, {0, 0}};
    assert((lis_point_replacement_lengths(a, edits) == Lengths{kN, kN - 2, kN - 1}));
}

} // namespace

int main([[maybe_unused]] int argc, [[maybe_unused]] char **argv)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (argc == 2 && std::string_view(argv[1]) == "invalid")
    {
        static_cast<void>(lis_point_replacement_lengths(std::array{3, 1, 2}, Edits{{0, 0}, {3, 5}}));
        return 1;
    }
#endif
    check_boundaries();
    check_types();
    exhaustive();
    random_cases();
    long_sequence();
}
