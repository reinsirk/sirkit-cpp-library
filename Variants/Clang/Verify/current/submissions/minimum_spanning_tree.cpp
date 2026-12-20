#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://judge.yosupo.jp/problem/minimum_spanning_tree

// Library: Graph/Minimum_Spanning_Tree.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Graph/Minimum_Spanning_Tree.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/minimum_spanning_tree.md
//
// API一覧
// SpanningTreeEdge: 無向辺{from,to,weight}。weightは符号付き64ビット。
// minimum_spanning_forest(n,edges): Kruskal法で選んだ辺の、入力列での添字を返す。
// 非連結なら各連結成分の最小全域木を求める。自己ループ、多重辺、負の重みも可。
// 出力は重みの昇順で、同じ重みでは入力順。頂点と辺の番号は0始まり。O(N+M log(M+1))時間・O(N+M)領域。
// 大きな入力は基数ソートで整列する。重み差と辺番号は64ビットに収まる場合だけ詰める。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_MINIMUM_SPANNING_TREE_DEFINED
#define SIRKIT_MINIMUM_SPANNING_TREE_DEFINED

struct SpanningTreeEdge
{
    int from;
    int to;
    std::int64_t weight;
};

namespace detail
{
inline void SortSpanningEdgeWeights(std::vector<std::uint64_t> &keys, int id_bits, int weight_bits)
{
    constexpr unsigned kDigitBits = 8;
    constexpr std::size_t kBuckets = 1U << kDigitBits;
    constexpr auto kDigitMask = kBuckets - 1;
    std::vector<std::uint64_t> temporary(keys.size());
    // 並べ替えでも各桁の度数は不変。4桁ずつ一度の走査で数える。
    for (int offset = 0; offset < weight_bits; offset += 32)
    {
        const int shift = offset + id_bits;
        std::array<std::array<std::size_t, kBuckets>, 4> counts{};
        const int digits = std::min(4, (weight_bits - offset + 7) / 8);
        for (auto key : keys)
        {
            const auto w = key >> shift;
            ++counts[0][w & kDigitMask];
            if (digits >= 2) ++counts[1][(w >> 8) & kDigitMask];
            if (digits >= 3) ++counts[2][(w >> 16) & kDigitMask];
            if (digits >= 4) ++counts[3][(w >> 24) & kDigitMask];
        }
        for (int digit = 0; digit < digits; ++digit)
        {
            auto &count = counts[digit];
            if (count[0] == keys.size()) continue;
            std::size_t seen = 0;
            for (auto &bucket : count)
            {
                const auto frequency = bucket;
                bucket = seen;
                seen += frequency;
            }
            for (auto key : keys)
            {
                temporary[count[(key >> (shift + digit * 8)) & kDigitMask]++] = key;
            }
            keys.swap(temporary);
        }
    }
}

inline void SortWideSpanningEdgeWeights(std::span<const SpanningTreeEdge> edges, std::uint64_t minimum,
                                        std::vector<std::uint64_t> &order)
{
    struct Key
    {
        std::uint64_t weight;
        std::size_t id;
    };

    constexpr int kDigitBits = 8;
    constexpr std::size_t kBuckets = 1U << kDigitBits;
    constexpr auto kDigitMask = kBuckets - 1;
    std::vector<Key> keys;
    keys.reserve(edges.size());
    std::uint64_t varying = 0;
    for (std::size_t id = 0; id < edges.size(); ++id)
    {
        const auto weight = static_cast<std::uint64_t>(edges[id].weight) - minimum;
        keys.push_back({weight, id});
        // The minimum becomes zero, so the OR marks all nonconstant digits.
        varying |= weight;
    }
    std::vector<Key> temporary(keys.size());
    while (varying != 0)
    {
        const int shift = std::countr_zero(varying) / kDigitBits * kDigitBits;
        varying &= ~(std::uint64_t{kDigitMask} << shift);
        std::array<std::size_t, kBuckets> count{};
        for (const auto &key : keys)
        {
            ++count[(key.weight >> shift) & kDigitMask];
        }
        std::size_t seen = 0;
        for (auto &bucket : count)
        {
            const auto frequency = bucket;
            bucket = seen;
            seen += frequency;
        }
        for (const auto &key : keys)
        {
            temporary[count[(key.weight >> shift) & kDigitMask]++] = key;
        }
        keys.swap(temporary);
    }
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        order[i] = keys[i].id;
    }
}
} // namespace detail

inline std::vector<std::size_t> minimum_spanning_forest(int n, std::span<const SpanningTreeEdge> edges)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (n < 0)
    {
        throw std::invalid_argument("minimum_spanning_forest: negative vertex count");
    }
#endif
    if (edges.empty())
    {
        return {};
    }

    constexpr std::size_t kRadixThreshold = 1024;
    const bool try_radix = edges.size() >= kRadixThreshold;
    auto minimum = edges.front().weight, maximum = minimum;
#ifdef SKIP_RUNTIME_CHECKS
    if (try_radix)
#endif
    {
        for (const auto &[from, to, weight] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (from < 0 || from >= n || to < 0 || to >= n)
            {
                throw std::out_of_range("minimum_spanning_forest: edge endpoint");
            }
#endif
            minimum = std::min(minimum, weight);
            maximum = std::max(maximum, weight);
        }
    }

    std::vector<std::size_t> result;
    if (n < 2)
    {
        return result;
    }
    std::vector<std::uint64_t> order(edges.size());
    auto id_mask = std::numeric_limits<std::uint64_t>::max();
    const auto unsigned_min = static_cast<std::uint64_t>(minimum);
    const auto weight_range = static_cast<std::uint64_t>(maximum) - unsigned_min;
    const int id_bits = std::bit_width(edges.size() - 1);
    const int weight_bits = std::bit_width(weight_range);
    const auto lighter = [](const auto &a, const auto &b) { return a.weight < b.weight; };
    if (try_radix && (weight_range == 0 || std::is_sorted(edges.begin(), edges.end(), lighter)))
    {
        std::iota(order.begin(), order.end(), std::uint64_t{0});
    }
    else if (try_radix && std::adjacent_find(edges.begin(), edges.end(),
                                             [](const auto &a, const auto &b)
                                             { return a.weight <= b.weight; }) == edges.end())
    {
        // 同じ重みの辺まで反転すると入力順が崩れるため、狭義降順だけを扱う。
        std::iota(order.rbegin(), order.rend(), std::uint64_t{0});
    }
    else if (try_radix && weight_bits <= 8)
    {
        // 1桁なら辺から直接数え、作業用のキー配列を省ける。
        std::array<std::size_t, 256> count{};
        for (const auto &edge : edges) ++count[static_cast<std::uint64_t>(edge.weight) - unsigned_min];
        std::partial_sum(count.begin(), count.end(), count.begin());
        for (std::size_t i = edges.size(); i-- > 0;)
        {
            const auto weight = static_cast<std::uint64_t>(edges[i].weight) - unsigned_min;
            order[--count[weight]] = i;
        }
    }
    else if (try_radix && weight_bits <= 64 - id_bits)
    {
        // 下位ビットに辺番号を載せ、上位の重みだけを安定に並べる。
        id_mask = (std::uint64_t{1} << id_bits) - 1;
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            order[i] = ((static_cast<std::uint64_t>(edges[i].weight) - unsigned_min) << id_bits) | i;
        }
        detail::SortSpanningEdgeWeights(order, id_bits, weight_bits);
    }
    else if (try_radix)
    {
        detail::SortWideSpanningEdgeWeights(edges, unsigned_min, order);
    }
    else
    {
        std::iota(order.begin(), order.end(), std::uint64_t{0});
        std::sort(order.begin(), order.end(), [&](auto a, auto b)
                  {
                      const auto left = edges[static_cast<std::size_t>(a)].weight;
                      const auto right = edges[static_cast<std::size_t>(b)].weight;
                      return left == right ? a < b : left < right;
                  });
    }

    std::vector<int> components(n, -1);
    const auto root = [&components](int vertex)
    {
        while (components[vertex] >= 0)
        {
            const int parent = components[vertex];
            if (components[parent] < 0)
            {
                return parent;
            }
            vertex = components[vertex] = components[parent];
        }
        return vertex;
    };
    const auto limit = static_cast<std::size_t>(n - 1);
    result.reserve(std::min(limit, edges.size()));
    const auto scan = [&]<bool Prefetch>()
    {
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            const auto key = order[i];
            // 重みが広く分布するときだけ、離れた位置の辺を先読みする。
            if constexpr (Prefetch)
            {
                if (i + 24 < order.size()) __builtin_prefetch(&edges[order[i + 24] & id_mask], 0, 1);
            }
            const auto id = static_cast<std::size_t>(key & id_mask);
            const auto &edge = edges[id];
            int a = root(edge.from), b = root(edge.to);
            if (a == b)
            {
                continue;
            }
            if (components[a] > components[b])
            {
                std::swap(a, b);
            }
            components[a] += components[b];
            components[b] = a;
            result.push_back(id);
            if (result.size() == limit)
            {
                break;
            }
        }
    };
    if (try_radix && weight_bits > 8) scan.template operator()<true>();
    else scan.template operator()<false>();
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify support: Verify/current/common/unsigned_decimal_input.hpp
// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_DECIMAL_INPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_DECIMAL_INPUT_DEFINED

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>

// 空白区切りの10桁以内の非負整数。入力の末尾には空白がなくてもよい。
class VerifyUnsignedDecimalInput
{
    static constexpr std::size_t capacity = 1 << 17;
    unsigned char buffer_[capacity + 11];
    std::size_t pos_ = 0, end_ = 0;

    void refill()
    {
        if (pos_ > end_) throw std::runtime_error("missing integer");
        end_ -= pos_;
        std::memmove(buffer_, buffer_ + pos_, end_);
        pos_ = 0;
        end_ += std::fread(buffer_ + end_, 1, capacity - end_, stdin);
        std::memset(buffer_ + end_, 0, 11);
    }

public:
    // AtMostEightDigits は8桁以下と保証できる欄だけで指定する。
    template <bool AtMostEightDigits = false>
    std::uint32_t next()
    {
        for (;;)
        {
            if (pos_ + 11 > end_) refill();
            if (pos_ == end_) throw std::runtime_error("missing integer");
            if (buffer_[pos_] > ' ') break;
            ++pos_;
        }
        const auto *p = buffer_ + pos_;
        if (p[1] <= ' ')
        {
            pos_ += 2;
            return *p - '0';
        }
        std::uint32_t value = 0;
        if constexpr (std::endian::native == std::endian::little)
        {
            std::uint64_t word;
            std::memcpy(&word, p, 8);
            // 数字はビット4が立ち、空白・改行・タブ・番兵では立たない。
            const unsigned len = std::countr_zero(~word & 0x1010101010101010ULL) / 8;
            word <<= ((8 - len) * 8) & 63;
            word &= 0x0f0f0f0f0f0f0f0fULL;
            const auto pairs = (word * 10 + (word >> 8)) & 0x00ff00ff00ff00ffULL;
            const auto quads = (pairs * 100 + (pairs >> 16)) & 0x0000ffff0000ffffULL;
            value = static_cast<std::uint32_t>(quads) * 10000 + static_cast<std::uint32_t>(quads >> 32);
            p += len;
        }
        if constexpr (!AtMostEightDigits || std::endian::native != std::endian::little)
        {
            while (*p > ' ') value = value * 10 + (*p++ - '0');
        }
        pos_ = static_cast<std::size_t>(p - buffer_);
        ++pos_;
        return value;
    }
};
#endif

// Verify support: Verify/current/common/unsigned_decimal_line.hpp
// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_DECIMAL_LINE_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_DECIMAL_LINE_DEFINED

// Verify support: Verify/current/common/unsigned_decimal_output.hpp
// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_DECIMAL_OUTPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_DECIMAL_OUTPUT_DEFINED

#include <charconv>
#include <cstdint>
#include <cstring>

// out から20バイト以上書けること。末尾の次の位置を返す。
inline char *verify_write_unsigned(char *out, std::uint64_t value)
{
    struct Digits
    {
        char table[10000][4];
        constexpr Digits()
        {
            for (unsigned i = 0; i < 10000; ++i)
            {
                unsigned x = i;
                for (int j = 3; j >= 0; --j)
                {
                    table[i][j] = static_cast<char>('0' + x % 10);
                    x /= 10;
                }
            }
        }
    };
    static constexpr Digits digits;
    // 9〜16桁では下8桁を一度に分離し、4桁ずつ転記する。
    if (value >= 100'000'000 && value < 10'000'000'000'000'000ULL)
    {
        const unsigned high = value / 100'000'000;
        const unsigned low = value % 100'000'000;
        if (high >= 10000)
        {
            out = std::to_chars(out, out + 4, high / 10000).ptr;
            std::memcpy(out, digits.table[high % 10000], 4);
            out += 4;
        }
        else out = std::to_chars(out, out + 4, high).ptr;
        std::memcpy(out, digits.table[low / 10000], 4);
        std::memcpy(out + 4, digits.table[low % 10000], 4);
        return out + 8;
    }
    return std::to_chars(out, out + 20, value).ptr;

}
#endif

#include <array>
#include <cstddef>
#include <cstdio>

// 空列も含め、空白区切りの非負整数列を1行出力する。
template <class ValueAt>
bool verify_unsigned_line(std::size_t count, ValueAt value_at)
{
    std::array<char, 64 * 1024> buffer;
    char *out = buffer.data();
    for (std::size_t i = 0; i < count; ++i)
    {
        if (out > buffer.data() + buffer.size() - 22)
        {
            const auto bytes = static_cast<std::size_t>(out - buffer.data());
            if (std::fwrite(buffer.data(), 1, bytes, stdout) != bytes) return false;
            out = buffer.data();
        }
        if (i) *out++ = ' ';
        out = verify_write_unsigned(out, value_at(i));
    }
    *out++ = '\n';
    const auto bytes = static_cast<std::size_t>(out - buffer.data());
    return std::fwrite(buffer.data(), 1, bytes, stdout) == bytes;
}
#endif

#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    VerifyUnsignedDecimalInput input;
    const int n = static_cast<int>(input.next<true>());
    const auto m = input.next<true>();
    std::vector<SpanningTreeEdge> edges;
    edges.reserve(m);
    for (std::size_t i = 0; i < m; ++i)
    {
        const int from = static_cast<int>(input.next<true>());
        const int to = static_cast<int>(input.next<true>());
        edges.push_back({from, to, input.next()});
    }
    const auto tree = minimum_spanning_forest(n, edges);
    std::uint64_t total = 0;
    for (auto id : tree) total += edges[id].weight;
    if (!verify_unsigned_line(1, [&](std::size_t) { return total; })) return 1;
    return !verify_unsigned_line(tree.size(), [&](std::size_t i) { return tree[i]; });
}
