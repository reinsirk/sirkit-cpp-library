// SPDX-License-Identifier: CC0-1.0
// 参考（変更する位置と値の絞り込み）: https://atcoder.jp/contests/abc360/editorial/10433
#include "Verify/current/common/fast_io.hpp"

#include <algorithm>
#include <utility>
#include <vector>

int main()
{
    int n{};
    verify_in >> n;
    std::vector<int> a(n);
    for (auto &value : a)
    {
        verify_in >> value;
    }
    // 変更後の部分列で直前に選んだ要素のすぐ右を、その値より 1 大きくする。
    // 直前の要素がなければ先頭を 0 にできる。
    std::vector<std::pair<int, int>> edits(n);
    edits[0] = {0, 0};
    for (int i = 1; i < n; ++i)
    {
        edits[i] = {i, a[i - 1] + 1};
    }
    const auto lengths = sirkit::lis_point_replacement_lengths(a, edits);
    verify_out << std::ranges::max(lengths) << '\n';
}
