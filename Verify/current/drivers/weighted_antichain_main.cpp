// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

int main()
{
    int n{};
    verify_in >> n;
    std::vector<std::string> words(n);
    std::vector<std::int64_t> weights(n);
    for (auto &s : words)
    {
        verify_in >> s;
    }
    for (auto &w : weights)
    {
        verify_in >> w;
    }
    std::vector<std::pair<int, int>> edges;
    for (int i = 0; i < n; ++i)
    {
        for (int j = 0; j < n; ++j)
        {
            if (i != j && words[j].find(words[i]) != std::string::npos)
            {
                edges.emplace_back(i, j);
            }
        }
    }
    verify_out << maximum_weight_antichain(weights, edges).weight << '\n';
}
