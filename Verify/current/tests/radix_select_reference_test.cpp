// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Radix_Select.cpp"
#include <cassert>
#include <cstdint>
#include <random>
#include <vector>

namespace {
template <class T>
void check(const std::vector<T> &input)
{
    auto sorted = input;
    std::sort(sorted.begin(), sorted.end());
    const auto n = input.size();
    assert(!sirkit::radix_select(input, n));
    if (n <= 300)
    {
        for (std::size_t i = 0; i < n; ++i)
            assert(sirkit::radix_select(input, i) == sorted[i]);
    }
    else
    {
        for (auto i : {std::size_t(0), std::size_t(1), n / 4, n / 2, n - 2, n - 1})
            assert(sirkit::radix_select(input, i) == sorted[i]);
    }
}

template <class T>
void exercise()
{
    std::mt19937_64 rng(12345);
    for (int n : {0, 1, 63, 64, 65, 66, 67, 68, 127, 256, 257, 4096, 200000})
    {
        std::vector<T> a(n);
        for (auto &x : a) x = static_cast<T>(rng());
        check(a);
        for (auto &x : a) x = static_cast<T>(rng() % 11);
        check(a);
    }
    std::vector<T> a(129, std::numeric_limits<T>::max());
    check(a);
    a[1] = std::numeric_limits<T>::min();
    check(a);
    for (std::size_t i = 0; i < a.size(); i += 2) a[i] = std::numeric_limits<T>::min();
    check(a);
    std::sort(a.begin(), a.end());
    check(a);
    std::reverse(a.begin(), a.end());
    check(a);
}
} // namespace

int main()
{
    exercise<std::int8_t>();
    exercise<std::uint8_t>();
    exercise<std::int16_t>();
    exercise<std::uint16_t>();
    exercise<std::int32_t>();
    exercise<std::uint32_t>();
    exercise<std::int64_t>();
    exercise<std::uint64_t>();
    // The two minima can be in one lane, two lanes, or the final tail.
    for (int pos : {1, 16, 64, 65})
    {
        std::vector<int> values(66, 4);
        values[0] = values[pos] = -1;
        check(values);
        for (auto &x : values) x = -x;
        check(values);
    }
    for (int n : {65, 66, 175, 176})
    {
        std::vector<int> v(n);
        for (int i = 0; i < n; ++i) v[i] = i % 2 ? n - i : i - n;
        check(v);
        std::reverse(v.begin(), v.end());
        check(v);
        for (int i = 0; i < n; ++i) v[i] = std::min(i, n - 1 - i);
        check(v);
        // The sampled entries stay ordered, but the two runs are not sorted.
        std::swap(v[3], v[n / 2 - 3]);
        v[5] = -100;
        check(v);
        for (int i = 0; i < n; ++i) v[i] = (i + n / 2) % n;
        check(v);
        for (int i = 0; i < n; ++i) v[i] = (i % 7 < 3) - 1;
        check(v);
    }
    // The chosen bucket can contain a single distinct value, or its first
    // element may have a nonzero global rank. Check both after compaction.
    std::vector<int> groups(270);
    std::mt19937 shuffle(21);
    for (int i = 0; i < 270; ++i)
        groups[i] = i < 90 ? -1000000 : i < 180 ? i : 1000000;
    std::shuffle(groups.begin(), groups.end(), shuffle);
    check(groups);
    int values[] = {4, -7, 6, 6};
    assert(sirkit::radix_select(values, 0) == -7);
    assert(sirkit::radix_select(std::span(values).subspan(1), 1) == 6);
    assert(values[0] == 4);
    // Outliers peel off one byte at a time while the central values stay together.
    std::vector<std::uint64_t> a(2000, 0);
    for (int i = 0; i < 8; ++i) a[i + 1] = std::uint64_t(1) << (8 * i);
    a.front() = a.back() = 42;
    check(a);
    a.front() = 1;
    a.back() = 0;
    a[a.size() / 2] = 2;
    check(a);
}
