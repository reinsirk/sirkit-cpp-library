// SPDX-License-Identifier: CC0-1.0
#include "../Math/Complex_DFT.cpp"
#include <cassert>
#include <cmath>
#include <complex>
#include <cstddef>
#include <iostream>
#include <vector>

int main()
{
    using C = std::complex<double>;
    std::vector<C> a{1, 2, 3, 4, 5};
    const auto original = a;
    sirkit::ComplexDFT plan(a.size());

    plan.forward(a);
    std::cout << std::round(a[0].real()) << '\n'; // 15
    plan.inverse(a);
    for (std::size_t i = 0; i < plan.size(); ++i)
    {
        assert(std::abs(a[i] - original[i]) < 1e-10);
    }

    // 同じ長さの2列を巡回畳み込みする。
    std::vector<C> b{1, 1, 0, 0, 0};
    plan.forward(a);
    plan.forward(b);
    for (std::size_t i = 0; i < plan.size(); ++i)
    {
        a[i] *= b[i];
    }
    plan.inverse(a);
    for (const auto x : a)
    {
        std::cout << std::round(x.real()) << '\n'; // 6, 3, 5, 7, 9
    }
}
