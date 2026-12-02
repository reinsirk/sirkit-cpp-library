// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Zobrist_Hash.cpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <random>
#include <vector>

using sirkit::ZobristHash;
using Value = ZobristHash::Value;

int main()
{
    constexpr Value zero;
    constexpr auto max = std::numeric_limits<std::uint64_t>::max();
    static_assert(Value{max, 3} + Value{2, max} == Value{1, 2});
    static_assert(Value{1, 2} - Value{2, 3} == Value{max, max});
    static_assert((Value{1, 3} ^ Value{3, 6}) == Value{2, 5});
    static_assert(Value{0, 1} != zero);

    const ZobristHash random_hash;
    const auto copy = random_hash;
    const auto fingerprint = random_hash(0);
    assert(fingerprint == copy(0));
    assert((fingerprint ^ Value{0, 1}) != fingerprint);
    static_assert(ZobristHash(42)(0) == ZobristHash(42)(0));
    static_assert(ZobristHash(42)(0) != ZobristHash(43)(0));
    std::mt19937_64 rng(57);
    const ZobristHash hash(rng());
    assert(hash(max) != hash(0));

    std::array<Value, 256> subsets{};
    constexpr std::array<std::uint64_t, 8> keys{0, 1, 2, 63, 64, max / 2, max / 2 + 1, max};
    for (std::size_t mask = 0; mask < subsets.size(); ++mask)
    {
        for (std::size_t bit = 0; bit < keys.size(); ++bit)
        {
            if ((mask >> bit) & 1)
            {
                subsets[mask] ^= hash(keys[bit]);
            }
        }
        for (std::size_t previous = 0; previous < mask; ++previous)
        {
            assert(subsets[previous] != subsets[mask]);
        }
    }
    for (std::size_t mask = 0; mask < subsets.size(); ++mask)
    {
        for (std::size_t bit = 0; bit < keys.size(); ++bit)
        {
            assert((subsets[mask] ^ hash(keys[bit])) == subsets[mask ^ (std::size_t{1} << bit)]);
        }
    }

    const auto prefixes = [&](const std::vector<std::uint64_t> &values)
    {
        std::vector<Value> result(values.size() + 1);
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            result[i + 1] = result[i];
            result[i + 1] += hash(values[i]);
        }
        return result;
    };
    for (int trial = 0; trial < 100; ++trial)
    {
        std::vector<std::uint64_t> a(12);
        for (auto &key : a)
        {
            key = keys[rng() % keys.size()];
        }
        auto b = a;
        std::shuffle(b.begin(), b.end(), rng);
        const auto pa = prefixes(a);
        const auto pb = prefixes(b);
        assert(pa.back() == pb.back());
        for (int query = 0; query < 24; ++query)
        {
            const auto l1 = rng() % a.size(), l2 = rng() % b.size();
            const auto length = rng() % (a.size() - std::max(l1, l2) + 1);
            std::vector x(a.begin() + l1, a.begin() + l1 + length);
            std::vector y(b.begin() + l2, b.begin() + l2 + length);
            std::sort(x.begin(), x.end());
            std::sort(y.begin(), y.end());
            assert((pa[l1 + length] - pa[l1] == pb[l2 + length] - pb[l2]) == (x == y));
        }
    }
    auto two = hash(7) + hash(7);
    two -= hash(7);
    assert(two == hash(7));
}
