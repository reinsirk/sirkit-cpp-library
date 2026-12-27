// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <vector>

int main()
{
    int n{};
    verify_in >> n;
    // 残った0をすべて1に変えても差は増えない。値1～5をラベル0～4に対応させる。
    sirkit::OrderedLabelCut cut(std::vector<int>(n * n, 5));
    for (int v = 0; v < n * n; ++v)
    {
        int value{};
        verify_in >> value;
        if (value != 0)
        {
            cut.fix(v, value - 1);
        }
    }
    const auto squared = [](int x, int y)
    {
        return (x - y) * (x - y);
    };
    for (int v = 0; v < n * n; ++v)
    {
        if (v >= n)
        {
            cut.add_pairwise(v - n, v, squared);
        }
        if (v % n != 0)
        {
            cut.add_pairwise(v - 1, v, squared);
        }
    }
    const auto result = cut.solve();
    for (int v = 0; v < n * n; ++v)
    {
        verify_out << result.labels[v] + 1 << ((v + 1) % n ? ' ' : '\n');
    }
}
