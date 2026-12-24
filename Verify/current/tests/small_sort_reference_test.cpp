// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Small_Sort.cpp"
#include <array>
#include <cassert>
#include <numeric>
#include <random>
#include <vector>

namespace {
using Key = std::int32_t;
void check(std::vector<Key> input, std::size_t offset = 0)
{
    const auto n = input.size();
    std::vector<Key> actual(offset + n + 3, 1234567);
    std::copy(input.begin(), input.end(), actual.begin() + offset);
    auto expected = actual;
    std::sort(expected.begin() + offset, expected.begin() + offset + n);
    sirkit::small_sort(std::span(actual).subspan(offset, n));
    assert(actual == expected);
    // No readable padding is required at the end of the allocation.
    sirkit::sort_int32(input);
    assert(std::equal(input.begin(), input.end(), expected.begin() + offset));
}
}

int main()
{
    sirkit::small_sort({});
    std::mt19937 rng(20261221);
    for (int n = 0; n <= 270; ++n) {
        std::vector<Key> a(n);
        for (int trial = 0; trial < 16; ++trial) {
            for (Key& x : a) x = static_cast<Key>(rng());
            check(a, trial % 8);
            for (Key& x : a) x = (x & 1) ? INT32_MIN : INT32_MAX;
            check(a);
        }
        std::iota(a.begin(), a.end(), -100);
        if (n >= 10) {
            std::swap(a[n-1], a[n-2]);
            check(a);
            a.back() = INT32_MIN;
            check(a);
            if (n >= 12) {
                a[n-3] = INT32_MIN;
                a.back() = 0;
                check(a);
                a[n-3] = a[n-2] + 1;
            }
            check(a);
            std::iota(a.begin(), a.end(), -100);
        }
        check(a);
        std::reverse(a.begin(), a.end());
        check(a);
        if (n > 9) {
            a.back() = INT32_MAX;
            check(a);
        }
        std::fill(a.begin(), a.end(), INT32_MAX);
        check(a);
    }
    std::vector<Key> a(129);
    std::iota(a.begin(), a.end(), 0);
    std::swap(a[8], a[128]);
    check(a);
    std::swap(a[19], a[48]);
    check(a);
    for (int n : {257, 258, 511, 512, 1023, 1024, 4096, 32768, 200000}) {
        a.resize(n);
        for (Key& x : a) x = static_cast<Key>(rng());
        check(a, 5);
        for (Key& x : a) x &= 1023;
        check(a);
        a[0] = 1024;
        check(a);
        // 分割後に1つの区間へ値が集中し、再分割が必要になる。
        for (Key& x : a) x = static_cast<Key>(rng() & 65535);
        a[1] = INT32_MIN;
        a[n-1] = INT32_MAX;
        check(a);
        std::iota(a.begin(), a.end(), -n);
        check(a);
        a.back() = INT32_MIN;
        check(a);
        std::iota(a.rbegin(), a.rend(), 0);
        check(a);
        // 3点が一致しても少数の例と、過半数だがサンプル点にはない例。
        a[0] = INT32_MIN;
        a[n/4] = a[n/2] = a[3*(n/4)] = 17;
        check(a);
        a[3*(n/4)] = 29;
        check(a);
        std::fill(a.begin(), a.end(), 0);
        a[1] = 1;
        a[n/2] = -1;
        check(a);
        a[n/2] = 0;
        check(a);
        a[n-1] = -3;
        check(a);
        if (n >= 4096) {
            // 同じ値だけの大きな区間が残る。
            for (int i = 0; i < n; ++i) a[i] = (i%2) ? INT32_MIN : INT32_MAX;
            check(a);
        }
    }
    for (int mask = 0; mask < (1 << 16); ++mask) {
        std::array<Key, 16> bits;
        for (int i = 0; i < 16; ++i) bits[i] = (mask >> i) & 1;
        auto expected = bits;
        std::sort(expected.begin(), expected.end());
        sirkit::small_sort(bits);
        assert(bits == expected);
    }
}
