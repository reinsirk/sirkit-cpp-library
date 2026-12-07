// SPDX-License-Identifier: CC0-1.0
#include "../DataStructure/Dynamic_Affine_Sequence.cpp"
#include <cassert>
#include <cstdint>
#include <vector>

int main()
{
    const std::vector<std::uint32_t> initial{1, 2, 3};
    sirkit::DynamicAffineSequence<> seq(initial);
    seq.insert(1, 4);
    seq.apply(0, 2, 2, 1);
    seq.reverse(1, 4);
    assert(seq.sum(0, 3) == 8);
    seq.erase(2);
    assert(seq.size() == 3);
    assert(seq.sum(0, seq.size()) == 15);
}
