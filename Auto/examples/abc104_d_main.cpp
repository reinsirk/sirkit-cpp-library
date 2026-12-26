// SPDX-License-Identifier: CC0-1.0
#include "generated.hpp"

#include <iostream>
#include <string>

int main()
{
    std::string s;
    std::cin >> s;
    std::cout << sirkit_synthesized::weighted_evaluate(s) << '\n';
}
