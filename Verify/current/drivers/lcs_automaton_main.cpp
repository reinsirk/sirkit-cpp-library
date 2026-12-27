// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <string>

int main()
{
    int n = 0;
    std::size_t m = 0;
    std::string pattern;
    verify_in >> n >> m >> pattern;
    const auto table = sirkit::LCSAutomaton(pattern).reachable("abcdefghijklmnopqrstuvwxyz");
    const auto answer = table.distribution<sirkit::ModInt998244353>(m);
    for (int i = 0; i <= n; ++i)
    {
        verify_out << answer[i].val() << (i == n ? '\n' : ' ');
    }
}
