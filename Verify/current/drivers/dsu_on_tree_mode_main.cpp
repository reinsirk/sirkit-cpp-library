// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstdint>
#include <vector>

int main()
{
    int n{}, given{}, palette{};
    std::uint32_t state{};
    verify_in >> n >> state >> given >> palette;
    auto advance = [&]
    {
        state = (state * 1103515245u + 12345u) & 0x7fffffffu;
    };
    std::vector<int> parent(n, -1), color(n);
    for (int v = 1; v < n; ++v)
    {
        if (v < given)
        {
            verify_in >> parent[v];
            --parent[v];
        }
        else
        {
            parent[v] = state % v;
            advance();
        }
    }
    for (int v = 0; v < n; ++v)
    {
        if (v < given)
        {
            verify_in >> color[v];
            --color[v];
        }
        else
        {
            color[v] = state % palette;
            advance();
        }
    }
    const sirkit::DsuOnTree tree(parent);
    struct Frequency
    {
        int generation = 0;
        int count = 0;
    };
    std::vector<Frequency> frequency(n);
    int generation = 1, maximum = 0, modes = 0;
    auto add = [&](int v)
    {
        auto &entry = frequency[color[v]];
        if (entry.generation != generation)
        {
            entry = {generation, 0};
        }
        if (++entry.count > maximum)
        {
            maximum = entry.count;
            modes = 1;
        }
        else if (entry.count == maximum)
        {
            ++modes;
        }
    };
    auto reset = [&]
    {
        // 次の集計で初めて使う色だけを、追加時に初期化する。
        ++generation;
        maximum = 0;
        modes = 0;
    };
    constexpr std::uint64_t kMod = 998244353;
    std::uint64_t sum = 0;
    tree.run_with_reset(add, reset, [&](int v)
    {
        const int vertex = v + 1;
        sum = (sum + static_cast<std::uint64_t>(maximum ^ vertex) * (modes ^ vertex)) % kMod;
    });
    verify_out << sum << '\n';
}
