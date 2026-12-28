// SPDX-License-Identifier: CC0-1.0
#include "../String/LCS_Automaton.cpp"

#include <cassert>
#include <cstdint>
#include <vector>

int main()
{
    const sirkit::LCSAutomaton machine("aba");
    auto mask = machine.step(machine.start(), 'b');
    assert(machine.size() == 3 && machine.length(mask) == 1);
    mask = machine.advance(mask, "xa");
    assert(machine.length(mask) == 2);
    assert(machine.prefix_length(mask, 2) == 1);

    const auto table = machine.reachable("ab", 8);
    const auto id = table.step(table.step(0, 'b'), 'a');
    assert(id < table.size() && table.mask(id) == mask && table.length(id) == 2);
    int choices = 0;
    for (const auto edge : table.transitions(id))
    {
        choices += edge.multiplicity;
    }
    assert(choices == 2);
    // aa、ab、baのLCS長は2、bbのLCS長は1。
    assert((table.distribution<std::uint64_t>(2) == std::vector<std::uint64_t>{0, 1, 3, 0}));
}
