// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#if __has_include(<lottery.h>)
#include <lottery.h>
#else
#include <iostream>
#endif

namespace
{
using Matrix = sirkit::WeightedWaveletMatrix<std::int64_t>;

struct Minimum
{
    int operator()(int a, int b) const { return std::min(a, b); }
};

Matrix red, blue;
sirkit::SparseTable<int, Minimum> bag_sizes;

std::int64_t color_limit(const Matrix &matrix, std::size_t left, std::size_t right)
{
    const auto half = static_cast<std::int64_t>((right - left) / 2);
    const auto prefix = matrix.partition_prefix_by_key(left, right, [half](std::int64_t key, const Matrix::CountSum &sum)
    {
        return key * (static_cast<std::int64_t>(sum.first) - half) <= sum.second;
    });
    const auto [count, weight] = prefix.accepted;
    // 境界の直前では sum(min(a[i], k)) = weight + (区間長-count)*k。
    return weight / (static_cast<std::int64_t>(count) - half);
}
}

void init(int n, int, std::vector<int> x, std::vector<int> y)
{
    const std::vector<std::int64_t> red_counts(x.begin(), x.end()), blue_counts(y.begin(), y.end());
    red = Matrix(red_counts, red_counts);
    blue = Matrix(blue_counts, blue_counts);
    for (int i = 0; i < n; ++i)
    {
        x[i] += y[i];
    }
    bag_sizes = sirkit::SparseTable<int, Minimum>(x, std::numeric_limits<int>::max());
}

int max_prize(int left, int right)
{
    return static_cast<int>(std::min({
        static_cast<std::int64_t>(bag_sizes.prod(left, right + 1)),
        color_limit(red, left, right + 1),
        color_limit(blue, left, right + 1)}));
}

#if !__has_include(<lottery.h>)
int main()
{
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    int n = 0, q = 0;
    if (!(std::cin >> n >> q))
    {
        return 0;
    }
    std::vector<int> x(n), y(n);
    for (auto &count : x)
    {
        std::cin >> count;
    }
    for (auto &count : y)
    {
        std::cin >> count;
    }
    init(n, q, std::move(x), std::move(y));

    // 採点側は全クエリを送った後で回答を読む。送信中にこちらから書くとパイプが詰まる。
    std::vector<std::pair<int, int>> queries(q);
    for (auto &[left, right] : queries)
    {
        std::cin >> left >> right;
    }
    for (const auto &[left, right] : queries)
    {
        std::cout << max_prize(left, right) << '\n';
    }
}
#endif
