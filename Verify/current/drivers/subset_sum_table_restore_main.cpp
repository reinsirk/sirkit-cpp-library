// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <vector>

int main()
{
    std::size_t n{}, target{};
    verify_in >> n >> target;
    std::vector<std::size_t> cards(n);
    for (auto &card : cards)
    {
        verify_in >> card;
    }
    const SubsetSumTable sums(cards);
    const auto chosen = sums.restore(target);
    if (!chosen)
    {
        verify_out << "-1\n";
        return 0;
    }
    verify_out << chosen->size() << '\n';
    for (std::size_t i = 0; i < chosen->size(); ++i)
    {
        if (i != 0)
        {
            verify_out << ' ';
        }
        verify_out << (*chosen)[i] + 1;
    }
    verify_out << '\n';
}
