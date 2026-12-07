// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Hafnian.cpp"
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

namespace
{
std::int64_t Direct(const std::vector<std::vector<std::int64_t>> &matrix, unsigned unmatched)
{
    if (unmatched == 0)
    {
        return 1;
    }
    const auto first = std::countr_zero(unmatched);
    unmatched ^= 1u << first;
    std::int64_t answer = 0;
    for (unsigned rest = unmatched; rest; rest &= rest - 1)
    {
        const auto next = std::countr_zero(rest);
        answer += matrix[first][next] * Direct(matrix, unmatched ^ (1u << next));
    }
    return answer;
}
}

int main()
{
    using Matrix = std::vector<std::vector<std::int64_t>>;
    std::mt19937 random(22971);
    for (std::size_t n = 0; n <= 12; n += 2)
    {
        for (int attempt = 0; attempt < 40; ++attempt)
        {
            // 対角と下三角は使わないことも確認する。
            Matrix matrix(n, std::vector<std::int64_t>(n, 929));
            for (std::size_t row = 0; row < n; ++row)
            {
                for (std::size_t col = row + 1; col < n; ++col)
                {
                    matrix[row][col] = static_cast<int>(random() % 7) - 3;
                }
            }
            assert(sirkit::hafnian(matrix) == Direct(matrix, (1u << n) - 1));
        }
    }
    using ResidueMatrix = std::vector<std::vector<std::uint32_t>>;
    constexpr std::uint32_t kModulus = 998244353;
    for (std::size_t n = 0; n <= 12; n += 2)
    {
        for (int attempt = 0; attempt < 20; ++attempt)
        {
            Matrix small(n, std::vector<std::int64_t>(n, 91));
            ResidueMatrix residues(n, std::vector<std::uint32_t>(n, std::numeric_limits<std::uint32_t>::max()));
            for (std::size_t i = 0; i < n; ++i)
            {
                for (std::size_t j = i + 1; j < n; ++j)
                {
                    small[i][j] = static_cast<int>(random() % 7) - 3;
                    residues[i][j] = static_cast<std::uint32_t>(small[i][j] + 4LL * kModulus);
                }
            }
            const auto direct = Direct(small, (1u << n) - 1) % kModulus;
            assert(sirkit::hafnian_mod_998244353(residues) == (direct + kModulus) % kModulus);
        }
    }
    for (const auto n : {18u, 26u, 34u, 40u})
    {
        // Every matching has the same product (-1)^(n/2). There are
        // (n-1)!! matchings, by choosing a partner for the first vertex.
        const ResidueMatrix residues(n, std::vector<std::uint32_t>(n, kModulus - 1));
        std::uint64_t expected = 1;
        for (unsigned i = 1; i < n; i += 2)
        {
            expected = expected * i % kModulus;
        }
        if ((n / 2) % 2 != 0)
        {
            expected = kModulus - expected;
        }
        assert(sirkit::hafnian_mod_998244353(residues) == expected);
    }
    assert(sirkit::hafnian_mod_998244353(ResidueMatrix(3, std::vector<std::uint32_t>(3, 1))) == 0);
    const ResidueMatrix independent{{0, 2, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 3}, {0, 0, 0, 0}};
    assert(sirkit::hafnian_mod_998244353(independent) == 6);
    const ResidueMatrix isolated{{0, 2, 1, 0}, {0, 0, 3, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}};
    assert(sirkit::hafnian_mod_998244353(isolated) == 0);
    assert(sirkit::hafnian(Matrix(3, std::vector<std::int64_t>(3, 1))) == 0);
    try
    {
        static_cast<void>(sirkit::hafnian(Matrix(41, std::vector<std::int64_t>(41))));
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
#ifndef SKIP_RUNTIME_CHECKS
    try
    {
        static_cast<void>(sirkit::hafnian(Matrix{{1, 2}, {3}}));
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
#endif
}
