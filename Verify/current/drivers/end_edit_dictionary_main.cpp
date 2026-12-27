// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <string>

int main()
{
    int n{};
    verify_in >> n;
    sirkit::EndEditDictionary words;
    words.insert("");
    std::string word;
    for (int i = 0; i < n; ++i)
    {
        verify_in >> word;
        verify_out << words.nearest_then_insert(word)->distance << '\n';
    }
}
