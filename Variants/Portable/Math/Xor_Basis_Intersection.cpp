// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Xor_Basis_Intersection.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/xor_basis_intersection.md
//
// API一覧
// xor_basis_intersection(left, right): 64bit整数をGF(2)のベクトルとして、両方のXOR生成空間に共通する部分の基底を返す。
// 入力は生成元の列。0・重複・従属を許す。空間が{0}なら空の基底を返す。
// ビット幅W=64、入力の総数Nに対してO((N+1)W)時間、O(W)補助領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_XOR_BASIS_INTERSECTION_DEFINED
#define SIRKIT_XOR_BASIS_INTERSECTION_DEFINED

inline std::vector<std::uint64_t> xor_basis_intersection(std::span<const std::uint64_t> left,
                                                         std::span<const std::uint64_t> right)
{
    if (left.empty() || right.empty())
    {
        return {};
    }
    constexpr auto kWidth = std::numeric_limits<std::uint64_t>::digits;
    std::array<std::uint64_t, kWidth> rows{}, origins{};
    std::uint64_t occupied = 0;
    for (auto value : left)
    {
        while (value != 0)
        {
            const auto index = std::bit_width(value) - 1;
            auto &row = rows[index];
            if (row == 0)
            {
                row = value;
                occupied |= std::bit_floor(value);
                break;
            }
            value ^= row;
        }
    }

    std::array<std::uint64_t, kWidth> common{};
    // 下位から連続して支点がある部分では、左の行だけですべての値を作れる。
    const auto covered = occupied & ~(occupied + 1);
    std::uint64_t pivots = 0;
    const auto reduce = [&](std::uint64_t value, std::uint64_t from_right)
    {
        unsigned steps = 0;
        // value XOR from_right は左の空間に属する。行を足すときは右由来の値も一緒に足す。
        while (value > covered)
        {
            const auto index = std::bit_width(value) - 1;
            auto &row = rows[index];
            if (row == 0)
            {
                row = value;
                origins[index] = from_right;
                return steps;
            }
            ++steps;
            value ^= row;
            from_right ^= origins[index];
        }
        // 残りを左の行だけで消せるとき、from_rightは両空間に属する。重複を除いて独立にする。
        while (from_right != 0)
        {
            auto &pivot = common[std::bit_width(from_right) - 1];
            if (pivot == 0)
            {
                pivot = from_right;
                pivots |= std::bit_floor(from_right);
                break;
            }
            from_right ^= pivot;
        }
        return steps;
    };

    // 短い消去では一括処理の準備を避ける。切り替えは性能だけに影響する。
    std::array<std::uint64_t, kWidth> residual;
    bool previous_long = false;
    std::uint64_t previous = 0;
    while (!right.empty())
    {
        const auto next = right.front();
        right = right.subspan(1);
        // 既に取り込んだ生成元をもう一度加えても、右の空間は変わらない。
        if (next == previous)
        {
            previous_long = false;
            continue;
        }
        previous = next;
        const auto steps = reduce(next, next);
        const bool long_chain = steps >= 5;
        const bool batch = previous_long && long_chain;
        previous_long = long_chain;
        if (!batch || right.size() < 4 || occupied == covered)
        {
            continue;
        }
        previous_long = false;
        // 左の支点を上位から消す。右の列が途中で変化しても、次のブロックで再判定する。
        const auto block = right.first(std::min(right.size(), residual.size()));
        right = right.subspan(block.size());
        std::uint64_t active = 0;
        for (std::size_t i = 0; i < block.size(); ++i)
        {
            active |= block[i];
            residual[i] = block[i];
        }
        // 消去で最上位ビットは上がらない。ブロックの全要素より上の支点を省く。
        if (active == 0)
        {
            continue;
        }
        const auto highest = std::bit_floor(active);
        const auto mask = highest | (highest - 1);
        for (auto bits = (occupied ^ covered) & mask; bits != 0;)
        {
            const auto pivot = rows[std::bit_width(bits) - 1];
            for (std::size_t i = 0; i < block.size(); ++i)
            {
                residual[i] = std::min(residual[i], residual[i] ^ pivot);
            }
            bits ^= std::bit_floor(bits);
        }
        for (std::size_t i = 0; i < block.size(); ++i)
        {
            reduce(residual[i], block[i]);
        }
    }
    std::vector<std::uint64_t> result;
    result.reserve(std::popcount(pivots));
    for (; pivots != 0; pivots &= pivots - 1)
    {
        result.push_back(common[std::countr_zero(pivots)]);
    }
    return result;
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
