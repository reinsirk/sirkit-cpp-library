// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <string>

int main()
{
    std::string s;
    verify_in >> s;
    sirkit::ModInt1000000007 ways = 1, a = 0, ab = 0, abc = 0;
    for (char c : s)
    {
        const int copies = c == '?' ? 3 : 1;
        abc = abc * copies + (c == 'C' || c == '?' ? ab : 0);
        ab = ab * copies + (c == 'B' || c == '?' ? a : 0);
        a = a * copies + (c == 'A' || c == '?' ? ways : 0);
        ways *= copies;
    }
    verify_out << abc.val() << '\n';
}
