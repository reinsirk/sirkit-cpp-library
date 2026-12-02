// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通・速度優先（入力検査を除外）。 所有・解放の省略は各APIの前提を参照。
// 生成元: Math/Floor_Quotients.cpp
// 参考（商の区間列挙）: https://nyaannyaan.github.io/library/math/enumerate-quotient.hpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/floor_quotients.md
//
// API一覧
// for_each_floor_quotient(n,visit): 1<=i<=nでfloor(n/i)が一定の各閉区間をi昇順に列挙する。
// visit(first,last,quotient)を区間ごとに呼ぶ。nはuint64_t。O(sqrt(n+1))時間・O(1)追加領域。
// enumerate_quotients(n): 相異なる商を昇順で返す。O(sqrt(n+1))時間・領域。
// n=0ではvisitを呼ばず、商の列は空。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <bit>
#include <cstdint>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_FLOOR_QUOTIENTS_DEFINED
#define SIRKIT_FLOOR_QUOTIENTS_DEFINED

template <class Visit>
void for_each_floor_quotient(std::uint64_t n, Visit &&visit)
{
    for (std::uint64_t first = 1; first <= n;)
    {
        const auto quotient = n / first;
        const auto last = first <= quotient ? first : n / quotient;
        visit(first, last, quotient);
        if (last == n)
        {
            return;
        }
        first = last + 1;
    }
}

inline std::vector<std::uint64_t> enumerate_quotients(std::uint64_t n)
{
    // high は平方根より大きく、middle は常に 2^32 未満。
    std::uint64_t root = 0;
    std::uint64_t high = std::uint64_t{1} << ((std::bit_width(n) + 1) / 2);
    while (high - root > 1)
    {
        const auto middle = (root + high) / 2;
        if (middle * middle <= n)
        {
            root = middle;
        }
        else
        {
            high = middle;
        }
    }

    const auto large_count = n / (root + 1);
    std::vector<std::uint64_t> result;
    result.reserve(root + large_count);
    for (std::uint64_t quotient = 1; quotient <= root; ++quotient)
    {
        result.push_back(quotient);
    }
    for (auto divisor = large_count; divisor > 0; --divisor)
    {
        result.push_back(n / divisor);
    }
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
