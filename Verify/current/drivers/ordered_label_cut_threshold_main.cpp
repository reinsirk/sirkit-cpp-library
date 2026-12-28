// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <vector>

int main()
{
    int n{}, m{};
    verify_in >> n >> m;
    // スキルごとの強化回数は0～4、各実績で報酬を得るかは0か1。
    std::vector<int> counts(n, 5);
    counts.resize(n + m, 2);
    sirkit::OrderedLabelCut cut(counts);
    for (int i = 0; i < n + m; ++i)
    {
        int value{};
        verify_in >> value;
        const int price = i < n ? value : -value;
        cut.add_unary(i, [price](int x)
                      {
                          return price * x;
                      });
    }
    for (int j = 0; j < m; ++j)
    {
        for (int i = 0; i < n; ++i)
        {
            int level{};
            verify_in >> level;
            if (level > 1)
            {
                cut.add_implication(n + j, 1, i, level - 1);
            }
        }
    }
    verify_out << -cut.solve().cost << '\n';
}
