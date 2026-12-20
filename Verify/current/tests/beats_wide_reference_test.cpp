// SPDX-License-Identifier: CC0-1.0
namespace sirkit {}
using namespace sirkit;
#include "../../../DataStructure/Segment_Tree_Beats.cpp"
#include <bit>
#include <cassert>
#include <iostream>
#include <random>

int main() {
    for (const std::size_t n : {5u, 6u, 7u, 8u, 9u, 33u}) {
        constexpr auto hi = std::numeric_limits<std::int64_t>::max();
        constexpr auto lo = std::numeric_limits<std::int64_t>::min();
        std::vector<std::int64_t> a(n, 0);
        a.front() = hi;
        a.back() = lo;
        SegmentTreeBeats tree(a);
        tree.add(1, n, 1);
        tree.add(0, n - 1, -1);
        --a.front();
        ++a.back();
        for (int sign : {1, -1}) {
            bool overflow = false;
            try { tree.add(sign > 0 ? 0 : 1, sign > 0 ? n - 1 : n, sign * 2); }
            catch (const std::overflow_error&) { overflow = true; }
            assert(overflow && tree.values() == a);
        }
        tree.chmin(0, n, 5);
        tree.chmax(0, n, -5);
        tree.add(0, n, 2);
        assert(tree.get(0) == 7 && tree.get(n - 1) == -3);
        assert(tree.sum(0, n) == 2 * static_cast<std::int64_t>(n));
    }
    assert(::sirkit::detail::CheckedBeatsNodeCount(2, 4) == 4);
    for (const std::size_t limit : {0u, 3u}) {
        bool rejected = false;
        try { (void)::sirkit::detail::CheckedBeatsNodeCount(2, limit); }
        catch (const std::length_error&) { rejected = true; }
        assert(rejected);
    }
    using ::sirkit::detail::BeatsWide;
    using ::sirkit::detail::beats_multiply;
    using ::sirkit::detail::beats_narrow;
    using Reference = __int128_t;
    std::mt19937_64 rng(0x128bea75);
    constexpr std::size_t base = std::size_t{1} << 42;
    const Reference squared_base = Reference(base) * base;
    auto from_reference = [&](Reference expected) {
        const auto top = static_cast<std::int64_t>(expected / squared_base);
        const auto middle = static_cast<std::int64_t>(expected % squared_base / base);
        const auto bottom = static_cast<std::int64_t>(expected % base);
        return beats_multiply(beats_multiply(BeatsWide(top), base) + BeatsWide(middle), base) + BeatsWide(bottom);
    };
    for (unsigned i = 0; i < 250000; ++i) {
        const auto a = std::bit_cast<std::int64_t>(rng()), b = std::bit_cast<std::int64_t>(rng());
        const auto n = static_cast<std::size_t>(rng() >> 2), m = static_cast<std::size_t>(rng() >> 2);
        const auto pa = beats_multiply(BeatsWide(a), n), pb = beats_multiply(BeatsWide(b), m);
        const Reference ra = Reference(a) * n, rb = Reference(b) * m;
        assert((pa < pb) == (ra < rb) && (pa == pb) == (ra == rb));
        assert(pa + pb == from_reference(ra + rb));
        assert(pa - pb == from_reference(ra - rb));
        assert(-pa == from_reference(-ra));
        assert(beats_narrow((pa + pb) - pa - pb) == 0);
        const auto expected = ra + rb;
        const bool fits = expected >= std::numeric_limits<std::int64_t>::min() && expected <= std::numeric_limits<std::int64_t>::max();
        try { const auto got = beats_narrow(pa + pb); assert(fits && got == expected); }
        catch (const std::overflow_error&) { assert(!fits); }
    }
    for (auto x : {std::numeric_limits<std::int64_t>::min(), std::int64_t{-1}, std::int64_t{0}, std::int64_t{1}, std::numeric_limits<std::int64_t>::max()})
        assert(beats_narrow(BeatsWide(x)) == x);
    std::cout << "beats wide arithmetic 250000 independent __int128 comparisons OK\n";
}
