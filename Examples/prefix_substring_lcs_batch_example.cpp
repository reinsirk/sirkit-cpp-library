// SPDX-License-Identifier: CC0-1.0
#include "../String/Prefix_Substring_LCS_Batch.cpp"
#include <iostream>
#include <vector>

int main()
{
    const std::vector<sirkit::PrefixSubstringLCSQuery> queries{
        {2, 1, 5}, // "ab" と "bcab"
        {2, 1, 4}, // "ab" と "bca"
        {0, 0, 3}  // "" と "zbc"
    };
    for (const auto length : sirkit::prefix_substring_lcs_batch("abc", "zbcab", queries))
    {
        std::cout << length << '\n'; // 2, 1, 0
    }
}
