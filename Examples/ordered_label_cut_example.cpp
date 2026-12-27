// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Ordered_Label_Cut.cpp"
#include <iostream>

int main()
{
    // 隣り合う2か所の高さは0～3。左を2に固定し、右を1高くするごとに費用2を払う。
    sirkit::OrderedLabelCut cut({4, 4, 2});
    cut.fix(0, 2);
    cut.add_unary(1, [](int y)
                  {
                      return 2 * y;
                  });

    // 段差の二乗と絶対値も費用に含める。
    cut.add_pairwise(0, 1, [](int x, int y)
                     {
                         return (x - y) * (x - y);
                     });
    cut.add_absolute_difference(0, 1);

    // 右の高さが2以上なら報酬5を受け取れる。変数2は受け取るときに1とする。
    cut.add_unary(2, [](int z)
                  {
                      return -5 * z;
                  });
    cut.add_implication(2, 1, 1, 2);
    const auto [cost, labels] = cut.solve();
    std::cout << cost << '\n'; // -1
    for (int label : labels)
    {
        std::cout << label << ' '; // 2 2 1
    }
    std::cout << '\n';
}
