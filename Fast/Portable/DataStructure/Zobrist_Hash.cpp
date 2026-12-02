// SPDX-License-Identifier: CC0-1.0 AND LicenseRef-SplitMix64-Public-Domain
// 生成版: コンパイラ共通・速度優先（入力検査を除外）。 所有・解放の省略は各APIの前提を参照。
// 生成元: DataStructure/Zobrist_Hash.cpp
// SplitMix64の最終混合: https://prng.di.unimi.it/splitmix64.c（LICENSES/LicenseRef-SplitMix64-Public-Domain.txt）
// 参考（集合の照合）: https://atcoder.jp/contests/abc250/editorial/3933
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/zobrist_hash.md
//
// API一覧
// ZobristHash()/ZobristHash(seed): 乱数源から種を選ぶ／uint64_tの種を指定する。O(1)。
// operator()(key): uint64_tのキーに対応するZobristHash::Valueを返す。O(1)、対応表の保持は不要。
// ZobristHash::Value{first,second}: 2個の64ビット値。Value{}は空の指紋。
//   ^/^=は各成分のXOR、+/-/+=/-=は各成分の法2^64での加減算、==/!=は両成分の比較。各O(1)。
//   集合では所属が切り替わるときにXOR、多重集合では追加・削除のたびに加減算する。
//   照合では同じ対応を使う。指紋の一致には衝突の可能性がある。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstdint>
#include <random>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_ZOBRIST_HASH_DEFINED
#define SIRKIT_ZOBRIST_HASH_DEFINED

class ZobristHash
{
public:
    struct Value
    {
        std::uint64_t first = 0;
        std::uint64_t second = 0;

        friend constexpr bool operator==(const Value &left, const Value &right) noexcept
        {
            return left.first == right.first && left.second == right.second;
        }

        constexpr Value &operator^=(Value other) noexcept
        {
            first ^= other.first;
            second ^= other.second;
            return *this;
        }

        constexpr Value &operator+=(Value other) noexcept
        {
            first += other.first;
            second += other.second;
            return *this;
        }

        constexpr Value &operator-=(Value other) noexcept
        {
            first -= other.first;
            second -= other.second;
            return *this;
        }

        friend constexpr Value operator^(Value left, Value right) noexcept
        {
            return left ^= right;
        }

        friend constexpr Value operator+(Value left, Value right) noexcept
        {
            return left += right;
        }

        friend constexpr Value operator-(Value left, Value right) noexcept
        {
            return left -= right;
        }
    };

    ZobristHash()
    {
        std::random_device random;
        std::uniform_int_distribution<std::uint64_t> word;
        first_seed_ = word(random);
        second_seed_ = word(random);
    }

    explicit constexpr ZobristHash(std::uint64_t seed) noexcept
        : first_seed_(mix(seed + kSeedStep)), second_seed_(mix(seed + 2 * kSeedStep))
    {}

    [[nodiscard]] constexpr Value operator()(std::uint64_t key) const noexcept
    {
        return {mix(key + first_seed_), mix(key ^ second_seed_)};
    }

private:
    static constexpr std::uint64_t kSeedStep = 0x9e3779b97f4a7c15ULL;

    static constexpr std::uint64_t mix(std::uint64_t value) noexcept
    {
        value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
        value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
        return value ^ (value >> 31);
    }

    std::uint64_t first_seed_;
    std::uint64_t second_seed_;
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
