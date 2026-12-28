// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <vector>

int main()
{
    std::size_t n{};
    verify_in >> n;
    std::vector<int> a(n), b(n);
    for (auto &x : a)
    {
        verify_in >> x;
    }
    for (auto &x : b)
    {
        verify_in >> x;
    }

    sirkit::ComplexDFT plan(n);
    std::vector<std::complex<double>> data(n), total(n);
    for (int mask = 1; mask <= 16; mask *= 2)
    {
        // OR が 0 になるのは両方のビットが 0 のとき。b を逆順に並べて巡回畳み込みを使う。
        for (std::size_t j = 0; j < n; ++j)
        {
            data[j] = {(a[j] & mask) ? 0.0 : 1.0, (b[n - 1 - j] & mask) ? 0.0 : 1.0};
        }
        plan.forward(data);
        // 自分自身との畳み込みの虚部には実部と虚部の積が 2 回ずつ現れる。
        for (std::size_t k = 0; k < n; ++k)
        {
            total[k] += static_cast<double>(mask) * data[k] * data[k];
        }
    }
    plan.inverse(total);
    int answer = 0;
    for (const auto x : total)
    {
        answer = std::max(answer, 31 * static_cast<int>(n) - static_cast<int>(std::round(x.imag() / 2)));
    }
    verify_out << answer << '\n';
}
