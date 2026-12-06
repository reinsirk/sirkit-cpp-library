// SPDX-License-Identifier: CC0-1.0
#include <sirkit/synthesis/dfa.hpp>

#include <iostream>

int main()
{
    const auto brute = [](std::string_view word) {
        return word.find("101") != std::string_view::npos;
    };
    // The target needs at most four states: no prefix, 1, 10, and already matched.
    const auto result = sirkit::synthesis::learn_bounded_dfa("01", 4, brute);
    result.automaton.write_dot(std::cout);
}
