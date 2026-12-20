// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Range_Add_Range_Min.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_add_range_min.md
//
// API一覧
// RangeAddRangeMin: std::vectorを渡して要素型を推論できる。
// RangeAddRangeMin<T>(n/values): n個の0または初期配列から構築。O(n)時間・領域。
// add(l,r,d): 半開区間[l,r)にdを加える。O(log(n+1))。
// minimum(l,r): 区間の最小値。空区間はnullopt。O(log(n+1))。
// all_minimum(): 全体の最小値、空ならnullopt。size(): 要素数。O(1)。
// 添字は0始まり。Tは符号付き整数、内部の最小値・保留中の加算・計算の中間値もTの範囲内であること。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_ADD_RANGE_MIN_DEFINED
#define SIRKIT_RANGE_ADD_RANGE_MIN_DEFINED

template <std::signed_integral T = std::int64_t>
class RangeAddRangeMin
{
    struct Node
    {
        T minimum = 0;
        T added = 0;
    };

public:
    explicit RangeAddRangeMin(std::size_t n = 0) : nodes_(Allocate(n))
    {
        if (n && !std::has_single_bit(n))
        {
            boundary_.resize(n + 1);
            Map(1, 0, n, std::bit_floor(n));
            boundary_[n] = 4 * std::bit_floor(n);
        }
    }

    explicit RangeAddRangeMin(std::span<const T> values) : RangeAddRangeMin(values.size())
    {
        const auto n = size();
        const auto base = std::bit_floor(n);
        if (boundary_.empty())
        {
            for (std::size_t i = 0; i < n; ++i)
            {
                nodes_[n + i].minimum = values[i];
            }
        }
        else
        {
            std::size_t i = 0, child = 2 * base;
            for (auto p = base; p < 2 * base; ++p)
            {
                const auto first = values[i++];
                if (boundary_[i] & 1)
                {
                    const auto second = values[i++];
                    nodes_[child++].minimum = first;
                    nodes_[child++].minimum = second;
                    nodes_[p].minimum = std::min(first, second);
                }
                else
                {
                    nodes_[p].minimum = first;
                }
            }
        }
        for (auto i = base; i > 1;)
        {
            Pull(--i);
        }
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return nodes_.size() / 2;
    }

    void add(std::size_t left, std::size_t right, T value)
    {
        CheckRange(left, right);
        if (left == right)
        {
            return;
        }
        if (const auto top = Top(left, right))
        {
            Apply(top, value);
            if (top != 1)
            {
                Pull(1);
            }
            return;
        }
        auto [l, r, a, b] = Locate(left, right);
        if (l == r)
        {
            AddEndpoint(l, a ? a : b, value);
        }
        else
        {
            // 両端から、区間に収まる最大の部分木を選ぶ。既存の保留加算を子へ移さない。
            const auto height = static_cast<std::size_t>(std::bit_width(l ^ r) - 1);
            const auto u = a ? 0 : std::min<std::size_t>(height, std::countr_zero(l));
            const auto v = b ? 0 : std::min<std::size_t>(height, std::countr_one(r));
            l >>= u;
            r >>= v;
            AddEndpoint(l, a, value);
            AddEndpoint(r, b, value);
            // 左端が左の子なら右隣も区間内。右端では左右を逆にする。
            for (auto i = u; i < height; ++i)
            {
                Apply(l ^ 1, l & 1 ? 0 : value);
                l /= 2;
                Pull(l);
            }
            for (auto i = v; i < height; ++i)
            {
                Apply(r ^ 1, r & 1 ? value : 0);
                r /= 2;
                Pull(r);
            }
        }
        while (l > 1)
        {
            l /= 2;
            const auto old = nodes_[l].minimum;
            Pull(l);
            if (nodes_[l].minimum == old)
            {
                break;
            }
        }
    }

    [[nodiscard]] std::optional<T> minimum(std::size_t left, std::size_t right) const
    {
        CheckRange(left, right);
        if (left == right)
        {
            return std::nullopt;
        }
        if (const auto top = Top(left, right))
        {
            return top == 1 ? nodes_[1].minimum : nodes_[top].minimum + nodes_[1].added;
        }
        auto [l, r, a, b] = Locate(left, right);
        T x = a ? nodes_[l].added + nodes_[a].minimum : nodes_[l].minimum;
        T y = b ? nodes_[r].added + nodes_[b].minimum : nodes_[r].minimum;

        // 兄弟になるまで左右を別に集約し、共通の祖先の加算は一度だけ足す。
        while (l / 2 != r / 2)
        {
            x = l & 1 ? x : std::min(x, nodes_[l ^ 1].minimum);
            y = r & 1 ? std::min(y, nodes_[r ^ 1].minimum) : y;
            l /= 2;
            r /= 2;
            x += nodes_[l].added;
            y += nodes_[r].added;
        }
        x = l == r ? (b ? y : x) : std::min(x, y);
        while (l > 1)
        {
            l /= 2;
            x += nodes_[l].added;
        }
        return x;
    }

    [[nodiscard]] std::optional<T> all_minimum() const noexcept
    {
        return nodes_.empty() ? std::optional<T>{} : std::optional<T>{nodes_[1].minimum};
    }

private:
    std::vector<Node> nodes_;

    static std::vector<Node> Allocate(std::size_t size)
    {
        if (size > std::vector<Node>().max_size() / 2)
        {
            throw std::length_error("RangeAddRangeMin: too many elements");
        }
        return std::vector<Node>(2 * size);
    }

    void CheckRange([[maybe_unused]] std::size_t left, [[maybe_unused]] std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size())
        {
            throw std::out_of_range("RangeAddRangeMin: range");
        }
#endif
    }

    // base = bit_floor(n)。節点 [base, 2*base) は各1～2要素を持つ。
    // 節点pの左端を2p、2要素の間を2p+1と表す。nが2の冪なら表は不要。
    std::vector<std::size_t> boundary_;

    void Map(std::size_t p, std::size_t l, std::size_t r, std::size_t base)
    {
        if (p >= base)
        {
            boundary_[l] = 2 * p;
            if (l + 1 < r)
            {
                boundary_[l + 1] = 2 * p + 1;
            }
            return;
        }
        const auto m = l + (r - l) / 2;
        Map(2 * p, l, m, base);
        Map(2 * p + 1, m, r, base);
    }

    // 根とその直下は境界表を引かずに区間を特定できる。
    std::size_t Top(std::size_t left, std::size_t right) const
    {
        if (left == 0)
        {
            if (right == size())
            {
                return 1;
            }
            return right == size() / 2 ? 2 : 0;
        }
        return right == size() && left == size() / 2 ? 3 : 0;
    }

    struct Range
    {
        std::size_t l, r; // 両端の節点（両端を含む）
        std::size_t a, b; // 端で片方だけ使う子の番号。節点全体なら0。
    };

    Range Locate(std::size_t left, std::size_t right) const
    {
        auto l = size() + left, end = size() + right;
        if (!boundary_.empty())
        {
            const auto x = boundary_[left], y = boundary_[right];
            if ((x | y) & 1)
            {
                // 2要素の節点だけ、子を2*base以降に左から詰める。
                // 境界iより前の余分な要素数は i - (boundary_[i]/2 - base)。
                const auto offset = 4 * std::bit_floor(size());
                return {x / 2, (y - 1) / 2, x & 1 ? offset + 2 * left - x : 0,
                        y & 1 ? offset + 2 * right - y - 1 : 0};
            }
            l = x / 2;
            end = y / 2;
        }
        // 両端が同時にそろう段まで一度に上がる。
        const auto shift = std::countr_zero(l | end);
        return {l >> shift, (end - 1) >> shift, 0, 0};
    }

    void AddEndpoint(std::size_t p, std::size_t child, T value)
    {
        if (child == 0)
        {
            Apply(p, value);
            return;
        }
        nodes_[child].minimum += value;
        nodes_[p].minimum = nodes_[p].added + std::min(nodes_[child].minimum, nodes_[child ^ 1].minimum);
    }

    void Apply(std::size_t p, T value)
    {
        nodes_[p].minimum += value;
        nodes_[p].added += value;
    }

    void Pull(std::size_t p)
    {
        nodes_[p].minimum = nodes_[p].added + std::min(nodes_[2 * p].minimum, nodes_[2 * p + 1].minimum);
    }
};

template <std::signed_integral T, class Allocator>
RangeAddRangeMin(const std::vector<T, Allocator> &)
    -> RangeAddRangeMin<T>;
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
