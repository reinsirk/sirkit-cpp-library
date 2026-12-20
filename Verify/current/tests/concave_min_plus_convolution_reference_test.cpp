// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Monge_Optimization.cpp"
#include "../../../Algorithm/Concave_Min_Plus_Convolution.cpp"
#include <array>
#include <cassert>
#include <deque>
#include <random>

namespace
{
constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
constexpr auto kMin = std::numeric_limits<std::int64_t>::min();

void check(std::span<const std::int64_t> a, std::span<const std::int64_t> b)
{
    const auto got = sirkit::min_plus_convolution_concave_arbitrary(a, b);
    if (a.empty() || b.empty())
    {
        assert(got.empty());
        return;
    }
    std::vector<std::int64_t> expected(a.size() + b.size() - 1, kMax);
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        for (std::size_t j = 0; j < b.size(); ++j)
        {
            expected[i + j] = std::min(expected[i + j], a[i] + b[j]);
        }
    }
    assert(got == expected);
}

template <class Exception, class Operation>
void expect_error(Operation run)
{
    try
    {
        run();
        assert(false);
    }
    catch (const Exception &)
    {
    }
}
}

int main()
{
    using sirkit::min_plus_convolution_concave_arbitrary;
    check({}, {});
    check(std::array<std::int64_t, 1>{0}, {});
    check(std::array<std::int64_t, 3>{kMin, 0, kMax}, std::array<std::int64_t, 2>{0, 0});
    check(std::array<std::int64_t, 3>{kMax, 0, kMin}, std::array<std::int64_t, 2>{0, 0});
    check(std::array<std::int64_t, 3>{0, kMax, 0}, std::array<std::int64_t, 2>{0, 0});
    std::mt19937 random(29481);
    for (int trial = 0; trial < 1700; ++trial)
    {
        std::vector<std::int64_t> a(random() % 80), b(random() % 85);
        int slope = 20;
        int value = -9;
        for (auto &x : a)
        {
            x = value;
            value += slope;
            slope -= static_cast<int>(random() % 4);
        }
        for (auto &x : b)
        {
            x = static_cast<int>(random() % 2000) - 1000;
        }
        check(a, b);
    }
    // 先頭の和が INT64_MAX でも後の行で小さくなることがある。
    for (int n : {9, 63, 64, 65, 127, 128, 129, 255, 513})
    {
        // b を区切った境目で両側の候補が競い、末尾の区画には1列だけが残る。
        std::vector<std::int64_t> x(n), y(2 * n + 1);
        for (int i = 0; i < n; ++i)
        {
            x[i] = kMax - i * i;
        }
        for (int j = 0; j <= 2 * n; ++j)
        {
            y[j] = -(j % 7);
        }
        check(x, y);
        std::reverse(x.begin(), x.end());
        check(x, y);
    }
    // 等差部分からの切り替え、交点の前後に同率候補が並ぶ場合。
    for (int trial = 0; trial < 80; ++trial)
    {
        const int n = 80 + static_cast<int>(random() % 300);
        const int m = 65 + static_cast<int>(random() % 450);
        std::vector<std::int64_t> x(n), y(m);
        int slope = static_cast<int>(random() % (2 * n));
        for (int i = 1; i < n; ++i)
        {
            x[i] = x[i - 1] + slope;
            slope -= trial % 2 == 0 ? 2 : static_cast<int>(random() % 3);
        }
        for (int j = 0; j < m; ++j)
        {
            y[j] = trial % 3 == 0 ? 2 * (j - m / 2) * (j - m / 2) : static_cast<int>(random() % (n * n));
        }
        check(x, y);
    }
    std::vector<std::int64_t> peak(3001);
    for (int i = 0; i <= 3000; ++i)
    {
        peak[i] = i * (3000 - i);
    }
    check(peak, std::vector<std::int64_t>(301, 0));
    check(peak, std::vector<std::int64_t>(3001, 4));
    // 最初の差は 2^64-1、次の差は -1。剰余だけを見ると同じになる。
    check(std::vector<std::int64_t>{kMin, kMax, kMax - 1, kMax - 2, kMax - 3,
                                    kMax - 4, kMax - 5, kMax - 6, kMax - 7, kMax - 8},
          std::vector<std::int64_t>(9, 0));

    // 右端付近にだけ安い列があり、左の区画で得た値が途中まで下回る。
    std::vector<std::int64_t> declining(4096), sparse(4096, 1'000'000'000);
    for (int i = 0; i < 4096; ++i)
    {
        declining[i] = -i * i;
    }
    sparse[0] = 0;
    sparse[255] = -1'000'000'000;
    check(declining, sparse);
    // a[i]=i のとき、各出力をb[j]-jのスライド最小値と照合できる。
    constexpr std::size_t kSize = 20'000;
    std::vector<std::int64_t> a(kSize), b(kSize);
    std::iota(a.begin(), a.end(), std::int64_t{0});
    for (auto &x : b)
    {
        x = static_cast<int>(random() % 2000);
    }
    const auto actual = min_plus_convolution_concave_arbitrary(a, b);
    std::deque<std::size_t> candidates;
    const auto value_at = [&](std::size_t j)
    {
        return b[j] - static_cast<std::int64_t>(j);
    };
    for (std::size_t k = 0; k < actual.size(); ++k)
    {
        if (k < b.size())
        {
            while (!candidates.empty() && value_at(candidates.back()) >= value_at(k))
            {
                candidates.pop_back();
            }
            candidates.push_back(k);
        }
        while (candidates.front() + a.size() <= k)
        {
            candidates.pop_front();
        }
        assert(actual[k] == static_cast<std::int64_t>(k) + value_at(candidates.front()));
    }
    expect_error<std::overflow_error>([]
                                      {
                                          min_plus_convolution_concave_arbitrary(std::array<std::int64_t, 2>{0, kMax}, std::array<std::int64_t, 1>{1});
                                      });
    expect_error<std::overflow_error>([]
                                      {
                                          min_plus_convolution_concave_arbitrary(std::array<std::int64_t, 1>{kMin}, std::array<std::int64_t, 1>{-1});
                                      });
#ifndef SKIP_RUNTIME_CHECKS
    expect_error<std::invalid_argument>([]
                                        {
                                            min_plus_convolution_concave_arbitrary(std::array<std::int64_t, 3>{0, kMin, 0}, std::array<std::int64_t, 1>{0});
                                        });
#endif
}
