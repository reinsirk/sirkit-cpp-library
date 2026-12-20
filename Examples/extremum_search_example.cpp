#include "../Algorithm/Extremum_Search.cpp"

#include <array>
#include <cassert>

int main()
{
    const std::array a{7, 3, 1, 4, 9};
    const auto f = [&](auto i) { return a[i]; };
    assert(sirkit::binary_local_minimum(5, f) == 2);
    assert(sirkit::interval_halving_local_minimum(5, f) == 2);
    assert(sirkit::ternary_unimodal_minimum(5, f) == 2);
    assert(sirkit::cyclic_binary_local_minimum(5, f) == 2);
    assert(sirkit::cyclic_interval_halving_local_minimum(5, f) == 2);
    assert(sirkit::cyclic_fibonacci_local_minimum(5, f) == 2);
    assert(sirkit::fibonacci_local_minimum(5, f) == 2);
    const auto [low, high] = sirkit::cyclic_local_extrema(5, f);
    assert(low == 2 && high == 4);
    const auto [l, r] = sirkit::golden_section_search(-1.0, 3.0, [](double x) { return x * x; });
    const auto [a1, a2] = sirkit::ternary_search(-1.0, 3.0, [](double x) { return x * x; });
    assert(a1 <= 0 && 0 <= a2);
    assert(l <= 0 && 0 <= r);
}
