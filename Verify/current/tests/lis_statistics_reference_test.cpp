// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_LIS_STATISTICS_DEFINED
#include "../../../Algorithm/LIS_Statistics.cpp"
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
using Indices = std::vector<std::size_t>;
constexpr auto kMaximum = std::numeric_limits<std::uint64_t>::max();
constexpr std::uint64_t kModulus = 1'000'000'007;
constexpr std::uint64_t kWord = std::uint64_t{1} << 32;
constexpr std::array<std::uint64_t, 8> kModuli{1, 2, 17, kModulus, kWord - 1, kWord, kWord + 1, kMaximum};

template <bool Strict, class T>
std::vector<Indices> enumerate(const std::vector<T> &values)
{
    assert(values.size() < std::numeric_limits<std::size_t>::digits);
    std::vector<Indices> optimal(1); // 空列が最初の解。
    std::size_t longest = 0;
    Indices indices;
    for (std::size_t mask = 1; mask < (std::size_t{1} << values.size()); ++mask)
    {
        indices.clear();
        bool increasing = true;
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            if (((mask >> i) & 1U) == 0)
            {
                continue;
            }
            if (!indices.empty())
            {
                const auto previous = indices.back();
                if (Strict ? !(values[previous] < values[i]) : static_cast<bool>(values[i] < values[previous]))
                {
                    increasing = false;
                    break;
                }
            }
            indices.push_back(i);
        }
        if (!increasing || indices.size() < longest)
        {
            continue;
        }
        if (indices.size() > longest)
        {
            longest = indices.size();
            optimal.clear();
        }
        optimal.push_back(indices);
    }
    return optimal;
}

void check_candidates(std::size_t n, const std::vector<Indices> &optimal, const sirkit::LISCandidates &result,
                      const std::vector<sirkit::LISMembership> &membership)
{
    const auto length = optimal.front().size();
    assert(result.idx.size() == n && result.cand.size() == length && membership.size() == n);
    std::vector<std::size_t> occurrences(n), masks(length);
    for (const auto &indices : optimal)
    {
        for (std::size_t j = 0; j < length; ++j)
        {
            const auto i = indices[j];
            assert(result.idx[i] == static_cast<std::ptrdiff_t>(j));
            ++occurrences[i];
            masks[j] |= std::size_t{1} << i;
        }
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        if (occurrences[i] == 0)
        {
            assert(result.idx[i] == -1);
        }
        using State = sirkit::LISMembership;
        const auto expected = occurrences[i] == 0 ? State::kNone : occurrences[i] == optimal.size() ? State::kAll : State::kSome;
        assert(membership[i] == expected);
    }
    const auto [first, last] = std::minmax_element(optimal.begin(), optimal.end());
    for (std::size_t j = 0; j < length; ++j)
    {
        Indices expected;
        for (std::size_t i = 0; i < n; ++i)
        {
            if ((masks[j] >> i) & 1U)
            {
                expected.push_back(i);
            }
        }
        assert(result.cand[j] == expected);
        assert(result.cand[j].front() == (*first)[j] && result.cand[j].back() == (*last)[j]);
    }
}

template <bool Strict, class T>
void check(const std::vector<T> &values)
{
    const auto optimal = enumerate<Strict>(values);
    const auto result = sirkit::lis_candidates<Strict>(values);
    check_candidates(values.size(), optimal, result, sirkit::lis_membership<Strict>(values));
    assert(sirkit::lis_positions<Strict>(values) == result.idx);
    for (const auto modulus : kModuli)
    {
        const auto counted = sirkit::count_lis<Strict>(values, modulus);
        assert(counted.length == optimal.front().size() && counted.count == optimal.size() % modulus);
    }
}

template <class T>
void check_both(const std::vector<T> &values)
{
    check<true>(values);
    check<false>(values);
}

// 各添字を末尾とする広義増加部分列を O(n^2) で数える。最後の枠は全末尾の集計用。
template <class T>
void check_weak_count(const std::vector<T> &values)
{
    const auto n = values.size();
    std::vector<sirkit::LISCount> dp(n + 1, {0, 1});
    for (std::size_t i = 0; i <= n; ++i)
    {
        for (std::size_t j = 0; j < i; ++j)
        {
            if (i < n && values[i] < values[j])
            {
                continue;
            }
            if (dp[j].length > dp[i].length)
            {
                dp[i] = dp[j];
            }
            else if (dp[j].length == dp[i].length)
            {
                assert(dp[i].count <= kMaximum - dp[j].count);
                dp[i].count += dp[j].count;
            }
        }
        if (i < n)
        {
            ++dp[i].length;
        }
    }
    for (const auto modulus : kModuli)
    {
        const auto result = sirkit::count_lis<false>(values, modulus);
        assert(result.length == dp[n].length && result.count == dp[n].count % modulus);
    }
}

void check_weak_boundaries()
{
    for (int distinct : {63, 64, 65})
    {
        std::vector<int> descending, mixed, repeated;
        for (int i = 0; i < distinct; ++i)
        {
            descending.push_back(distinct - i);
            // 17は各種類数と互いに素。小さい値と大きい値の間にも新しい値を挿入する。
            mixed.insert(mixed.end(), 2, 17 * i % distinct);
            repeated.insert(repeated.end(), 2, 4 * i);
        }
        check_weak_count(descending);
        check_weak_count(mixed);
        // 236を2個足すと、最小の末尾値が240だった2層は236にまとまる。
        // 64種類なら237で同様にまとめた後、241と249で区間が分かれて65種類になる。
        // 続けて直前の解を伸ばす場合と、別の長さの解から伸ばす場合を確かめる。
        for (int x : {236, 236, 237, 237, 241, 249, 250, 250, 244, 260, 260, 250, 260})
        {
            repeated.push_back(x);
            check_weak_count(repeated);
        }
        std::vector<double> floating(repeated.begin(), repeated.end());
        floating.front() = -0.0;
        floating.push_back(std::numeric_limits<double>::infinity());
        check_weak_count(floating);
    }

    // 降順の64組から各1個を選ぶので2^64通り。65個目の末尾値を作る128は必ず選ぶ。
    std::vector<int> pairs;
    for (int x = 0; x < 128; x += 2)
    {
        pairs.push_back(x + 1);
        pairs.push_back(x);
    }
    auto extended = pairs;
    extended.push_back(128);
    for (const auto modulus : kModuli)
    {
        const auto expected = (kMaximum % modulus + 1) % modulus;
        const auto before = sirkit::count_lis<false>(pairs, modulus);
        const auto after = sirkit::count_lis<false>(extended, modulus);
        assert(before.length == 64 && before.count == expected);
        assert(after.length == 65 && after.count == expected);
    }
}

struct LessOnly
{
    struct Comparison
    {
        bool result;
        explicit operator bool() const
        {
            return result;
        }
    };

    int value;
    explicit LessOnly(int x)
        : value(x)
    {
    }
    LessOnly(const LessOnly &) = delete;
    LessOnly(LessOnly &&) = default;
    Comparison operator<(const LessOnly &other) const
    {
        // 異なる値でも比較上は同値になる。
        return {value / 2 < other.value / 2};
    }
};

// ライブラリ内部の呼び出しが、引数依存の名前探索で利用側の同名関数を拾わないことを確認する。
template <bool>
bool lis_precedes(const LessOnly &, const LessOnly &) = delete;
template <bool, class Layer>
std::size_t lis_layer(const std::vector<LessOnly> &, std::size_t, const std::vector<Layer> &) = delete;

template <class F>
void expect_invalid(F operation)
{
    try
    {
        operation();
    }
    catch (const std::invalid_argument &)
    {
        return;
    }
    assert(false);
}

#ifndef SKIP_RUNTIME_CHECKS
template <bool Strict>
void check_nan(const std::vector<double> &invalid)
{
    expect_invalid([&] { (void)sirkit::lis_candidates<Strict>(invalid); });
    expect_invalid([&] { (void)sirkit::lis_positions<Strict>(invalid); });
    expect_invalid([&] { (void)sirkit::lis_membership<Strict>(invalid); });
    expect_invalid([&] { (void)sirkit::count_lis<Strict>(invalid); });
}
#endif
} // namespace

int main()
{
    // 3種類の値からなる長さ7以下の全列について、空の部分列を含めて調べる。
    for (std::size_t n = 0, total = 1; n <= 7; ++n, total *= 3)
    {
        std::vector<int> values(n);
        for (std::size_t code = 0; code < total; ++code)
        {
            auto rest = code;
            for (auto &value : values)
            {
                value = static_cast<int>(rest % 3) - 1;
                rest /= 3;
            }
            check_both(values);
        }
    }
    check_both(std::vector<int>{1, 4, 3, 2, 5});
    check_both(std::vector<bool>{true, false, false, true});
    check_both(std::vector<bool>{false, true, true, false, true, false});
    const auto lo = std::numeric_limits<std::int64_t>::min();
    const auto hi = std::numeric_limits<std::int64_t>::max();
    check_both(std::vector<std::int64_t>{hi, lo, 0, lo, hi});
    const auto inf = std::numeric_limits<double>::infinity();
    check_both(std::vector<double>{-inf, 0.0, inf, -0.0, -inf, inf});
    std::vector<LessOnly> keys;
    for (int x : {6, 2, 5, 4, 10, 8})
    {
        keys.emplace_back(x);
    }
    check_both(keys);
    check_weak_boundaries();

    std::mt19937 random(869243);
    for (int trial = 0; trial < 300; ++trial)
    {
        std::vector<int> values(random() % 13);
        for (auto &value : values)
        {
            value = static_cast<int>(random() % 13) - 6;
        }
        check_both(values);
    }

    // 2^64通りをUINT64_MAXで割った余りは1。
    std::vector<int> values(128);
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        values[i] = static_cast<int>(i / 2);
    }
    const auto wrapped = sirkit::count_lis(values, kMaximum);
    assert(wrapped.length == 64 && wrapped.count == 1);
    const auto [idx, cand] = sirkit::lis_candidates(values);
    assert(idx.size() == values.size() && cand.size() == 64 && sirkit::lis_positions(values) == idx);
    for (std::size_t j = 0; j < cand.size(); ++j)
    {
        assert(cand[j] == Indices({2 * j, 2 * j + 1}));
        assert(idx[2 * j] == static_cast<std::ptrdiff_t>(j) && idx[2 * j + 1] == idx[2 * j]);
    }

    // 末尾を64, 63, 64にすると、最後の64につながらない2^63通りを余り1から引く。
    values[126] = 64;
    values.push_back(64);
    const auto reduced = sirkit::count_lis(values, kMaximum);
    assert(reduced.length == 65 && reduced.count == (std::uint64_t{1} << 63));

    constexpr std::size_t kSize = 200'000;
    values.resize(kSize);
    std::uint64_t power = 1;
    for (std::size_t i = 0; i < values.size(); i += 2)
    {
        values[i] = values[i + 1] = static_cast<int>(i / 2);
        power = power * 2 % kModulus;
    }
    const auto result = sirkit::count_lis(values);
    assert(result.length == kSize / 2 && result.count == power);
    const auto sorted = sirkit::count_lis<false>(values);
    assert(sorted.length == kSize && sorted.count == 1);
    for (const auto member : sirkit::lis_membership(values))
    {
        assert(member == sirkit::LISMembership::kSome);
    }

    for (std::size_t i = 0; i < kSize; i += 2)
    {
        values[i] = 1;
        values[i + 1] = 0;
    }
    const auto alternating = sirkit::count_lis<false>(values, 17);
    assert(alternating.length == kSize / 2 && alternating.count == (kSize / 2 + 1) % 17);

    expect_invalid([&] { (void)sirkit::count_lis(values, 0); });
    expect_invalid([&] { (void)sirkit::count_lis<false>(std::vector<int>{1, 1}, 0); });
#ifndef SKIP_RUNTIME_CHECKS
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    for (const auto &invalid : {std::vector<double>{nan}, std::vector<double>{1, nan, 2}, std::vector<double>{1, 2, nan}})
    {
        check_nan<true>(invalid);
        check_nan<false>(invalid);
    }
    std::vector<double> late_nan(66);
    std::iota(late_nan.begin(), late_nan.end(), 0.0);
    late_nan.back() = nan;
    check_nan<false>(late_nan);
#endif
}
