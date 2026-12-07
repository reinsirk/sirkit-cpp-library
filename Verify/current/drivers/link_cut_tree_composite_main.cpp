// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include "Verify/current/common/unsigned_block_input.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
struct Affine
{
    std::uint32_t a, b;
};

struct Compose
{
    static constexpr std::uint64_t mod = 998244353;

    Affine operator()(Affine first, Affine second) const noexcept
    {
        return {
            static_cast<std::uint32_t>(std::uint64_t{first.a} * second.a % mod),
            static_cast<std::uint32_t>((std::uint64_t{first.b} * second.a + second.b) % mod)
        };
    }
};

class Input
{
#ifdef SKIP_RUNTIME_CHECKS
    VerifyUnsignedBlockInput input_;
    std::array<std::uint32_t, 512> buffer_{};
    std::size_t next_ = buffer_.size();
#endif

public:
    std::uint32_t operator()()
    {
#ifdef SKIP_RUNTIME_CHECKS
        if (next_ == buffer_.size())
        {
            input_.read(buffer_);
            next_ = 0;
        }
        return buffer_[next_++];
#else
        std::uint32_t value{};
        verify_in >> value;
        return value;
#endif
    }
};

std::vector<int> ReadParents(int n, Input &read)
{
    std::vector<int> parents(n, -1), degree(n), neighbors(n), leaves;
    leaves.reserve(n);
    for (int i = 1; i < n; ++i)
    {
        const auto u = static_cast<int>(read()), v = static_cast<int>(read());
        ++degree[u];
        ++degree[v];
        neighbors[u] ^= v;
        neighbors[v] ^= u;
    }
    for (int v = 0; v < n; ++v)
    {
        if (degree[v] == 1)
        {
            leaves.push_back(v);
        }
    }
    // A leaf has exactly one remaining neighbor. Peeling the leaf
    // records that neighbor as its parent and leaves one root.
    for (std::size_t i = 0; i < leaves.size(); ++i)
    {
        const auto u = leaves[i];
        if (degree[u] == 1)
        {
            const auto v = neighbors[u];
            parents[u] = v;
            degree[u] = 0;
            neighbors[v] ^= u;
            if (--degree[v] == 1)
            {
                leaves.push_back(v);
            }
        }
    }
    return parents;
}
}

int main()
{
    Input read;
    const auto n = static_cast<int>(read());
    auto count = read();
    std::vector<Affine> values(n);
    for (auto &value : values)
    {
        value = {read(), read()};
    }
    const auto parents = ReadParents(n, read);
    auto tree = LinkCutTree<Affine, Compose>::from_parents(values, parents, Affine{1, 0});
    while (count-- != 0)
    {
        const auto type = read();
        const auto first = static_cast<int>(read());
        if (type == 0)
        {
            const auto last = static_cast<int>(read());
            const auto from = static_cast<int>(read());
            const auto to = static_cast<int>(read());
            tree.cut(first, last);
            tree.link(from, to);
        }
        else if (type == 1)
        {
            tree.set(first, {read(), read()});
        }
        else
        {
            const auto last = static_cast<int>(read());
            const auto x = read();
            const auto result = *tree.path_prod(first, last);
            verify_out << (std::uint64_t{result.a} * x + result.b) % Compose::mod << '\n';
        }
    }
}
