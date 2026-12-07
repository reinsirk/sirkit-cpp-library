// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include "Verify/current/common/dirichlet_residue.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    int cases{};
    verify_in >> cases;
    while (cases-- > 0)
    {
        std::uint64_t n{};
        verify_in >> n;
        const sirkit::DirichletPrefixSums<VerifyDirichletResidue> layout(n);
        const auto size = static_cast<std::size_t>(layout.size());
        std::vector<VerifyDirichletResidue> divisor(size);
        for (auto &value : divisor)
        {
            std::uint32_t residue{};
            verify_in >> residue;
            value = residue;
        }
        const auto result = layout.inverse(divisor, VerifyDirichletResidue{1} / divisor.front());
        for (std::size_t i = 0; i < size; ++i)
        {
            verify_out << result[i].get() << (i + 1 == size ? '\n' : ' ');
        }
    }
}
