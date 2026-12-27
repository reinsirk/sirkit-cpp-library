// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Dominance_Chain_Cover.cpp"

#include <array>
#include <cassert>
#include <functional>
#include <utility>

int main()
{
    const std::array points{std::pair{1, 3}, std::pair{2, 1}, std::pair{2, 2}, std::pair{3, 4}};
    const auto [chains, antichain] = sirkit::dominance_chain_certificate(points);
    assert(chains.size() == 2 && antichain.size() == 2);

    // xを狭義増加にすると、(2, 1)と(2, 2)も別の列に入る。
    assert(sirkit::minimum_dominance_chain_count(points, true, false) == 3);

    // xが増え、yが減る向きに並べる。同じ座標を続けて使ってもよい。
    const auto descending = sirkit::dominance_chain_certificate(points, false, false, std::less<>{}, std::greater<>{});
    assert(descending.chains.size() == 2);
}
