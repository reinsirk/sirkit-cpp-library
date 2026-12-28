// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_WAVELET_MATRIX_DEFINED
#include "../../../DataStructure/Wavelet_Matrix.cpp"
#endif
#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Index = std::size_t;
template <class T>
void check(const std::vector<T> &values, Index queries)
{
    using Matrix = sirkit::WaveletMatrix<T>;
    Matrix wm(values);
    const auto n = values.size();
    std::mt19937_64 rng(1234 + queries);
    std::vector<typename Matrix::KthQuery> positions;
    std::vector<typename Matrix::RankQuery> counts;
    std::vector<T> expected_values;
    std::vector<Index> expected_counts;
    for (Index j = 0; j < queries; ++j)
    {
        Index l = rng() % n, r = rng() % n;
        if (l > r)
        {
            std::swap(l, r);
        }
        ++r;
        Index k = rng() % (r - l);
        positions.push_back({l, r, k});
        std::vector<T> v(values.begin() + l, values.begin() + r);
        std::nth_element(v.begin(), v.begin() + k, v.end());
        expected_values.push_back(v[k]);
        assert(wm.kth_smallest(l, r, k) == v[k]);
        T a = values[rng() % n], b = values[rng() % n];
        if (j % 4 == 1)
        {
            a = std::numeric_limits<T>::min();
        }
        if (j % 4 == 2)
        {
            b = std::numeric_limits<T>::max();
        }
        if (j % 4 == 3 && a != std::numeric_limits<T>::max())
        {
            ++a;
        }
        if (j % 2 == 0 && a > b)
        {
            std::swap(a, b);
        }
        assert(wm.range_freq(l, r, a, b) == static_cast<Index>(std::count_if(v.begin(), v.end(), [&](T x)
                                                                             {
                                                                                 return a <= x && x < b;
                                                                             })));
        if (j % 11 == 0)
        {
            l = r;
        }
        counts.push_back({l, r, a});
        expected_counts.push_back(static_cast<Index>(std::count(values.begin() + l, values.begin() + r, a)));
    }
    assert(wm.kth_smallest_batch(positions) == expected_values);
    assert(wm.rank_batch(counts) == expected_counts);
    Matrix target(std::move(wm));
    assert(wm.empty());
    assert(target.access(0) == values.front() && target.access(n - 1) == values.back());
    wm = target;
    wm.build(std::vector<T>{T(0), T(1)});
    swap(wm, target);
    assert(wm.access(0) == values.front() && wm.access(n - 1) == values.back());
    assert(target.access(0) == 0 && target.access(1) == 1);
}

template <class T>
void test_type()
{
    std::vector<T> data(201);
    std::mt19937_64 rng(441);
    for (auto &x : data)
    {
        x = static_cast<T>(rng());
    }
    data.front() = std::numeric_limits<T>::min();
    data.back() = std::numeric_limits<T>::max();
    for (Index q : {0, 1, 7, 8, 9, 383, 384, 385, 768, 769})
    {
        check<T>(data, q);
    }
}

#ifndef SKIP_RUNTIME_CHECKS
template <class F>
void rejects(F &&f)
{
    try
    {
        f();
        assert(false);
    }
    catch (const std::out_of_range &)
    {
    }
}
#endif
}

int main()
{
#if !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_WAVELET_FORCE_SOFTWARE) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
    for (bool bmi2 : {false, true})
        for (bool popcnt : {false, true})
            assert(sirkit::detail::wavelet_use_bzhi(bmi2, popcnt) == (bmi2 && popcnt));
#endif
    test_type<std::int8_t>();
    test_type<std::uint16_t>();
    test_type<std::int32_t>();
    test_type<std::uint32_t>();
    test_type<std::int64_t>();
    test_type<std::uint64_t>();
    check<int>({1}, 30);
    check<int>({0, 1024, 1024, 0, 1024, 0}, 30);
    check<int>({-4, -3, -3, -4}, 30);
    check<int>({-4, -4, -4, -4}, 30);
    std::vector<int> compressed(5500);
    for (int i = 0; i < 5500; ++i)
    {
        compressed[i] = 100000 * (i % 15 - 7);
    }
    check(compressed, 405);
    using Matrix = sirkit::WaveletMatrix<int>;
    Matrix empty;
    assert(empty.kth_smallest_batch({}).empty() && empty.rank_batch({}).empty());
    std::vector<Matrix::RankQuery> all_empty(400, {0, 0, 0});
    assert(empty.rank_batch(all_empty) == std::vector<Index>(400, 0));
    Matrix m(std::vector{22, 9, 17, 25});
#ifndef SKIP_RUNTIME_CHECKS
    std::vector<Matrix::KthQuery> k(386, {1, 3, 1});
    k.back().k = 2;
    rejects([&]
            {
                m.kth_smallest_batch(k);
            });
    k.back() = {3, 2, 0};
    rejects([&]
            {
                m.kth_smallest_batch(k);
            });
    all_empty.back().right = 5;
    rejects([&]
            {
                m.rank_batch(all_empty);
            });
#endif
    assert(m.range_freq(0, 4, 9, 22) == 2);
    for (int t = 0; t < 4; ++t)
    {
        const Matrix w(std::vector{1, 2, 1, 2});
        for (int u = 0; u < 5; ++u)
        {
            assert(w.range_freq(0, 4, t, u) == 2U * ((t <= 1 && 1 < u) + (t <= 2 && 2 < u)));
        }
    }
}
