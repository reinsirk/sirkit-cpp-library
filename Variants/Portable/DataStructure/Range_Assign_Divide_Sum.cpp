// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Range_Assign_Divide_Sum.cpp
// 参考（区間除算と計算量）: https://atcoder.jp/contests/abc256/editorial/4113
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_assign_divide_sum.md
//
// API一覧
// RangeAssignDivideSum() / (n,x=0) / (std::span<const std::int64_t> a): 空列、同じ値n個、配列から構築。O(n+1)時間・領域。
// 値は非負のstd::int64_t、区間は0始まりの半開区間。size()/empty(): 長さ/空判定。O(1)。
// assign(l,r,x): [l,r)をxに置き換える。O(log(n+2))。
// divide(l,r,d): [l,r)の各値を正整数dで割り、小数部分を切り捨てる。1回は最悪O(n+1)。
// 初期値と代入値の最大をUとすると、構築とq回のassign/divideは合計O((n+1+q log(n+2)) log(U+2))。
// sum(l,r): [l,r)の和。std::int64_tに収まらなければoverflow_error。get(i): 位置iの値。各O(log(n+2))。
// values(): 現在の列のコピー。O(n+1)。オブジェクトのコピーも独立で、上の合計時間では新たな構築と数える。
// 移動構築はO(1)。別のオブジェクトへの移動後、移動元は空列。
// SKIP_RUNTIME_CHECKSで範囲と値の非負検査を省く。除数、容量、和の上限は常に検査。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_ASSIGN_DIVIDE_SUM_DEFINED
#define SIRKIT_RANGE_ASSIGN_DIVIDE_SUM_DEFINED

class RangeAssignDivideSum
{
    using Value = std::uint64_t;
    static constexpr Value kTooLarge = Value{1} << std::numeric_limits<std::int64_t>::digits;
    static constexpr Value kMixed = kTooLarge;

    struct Node
    {
        Value sum = 0;
        // 下位63ビットが最大値、最上位ビットが立っていれば値が混在する。
        Value state = 0;

        bool same() const noexcept
        {
            return state < kMixed;
        }

        Value maximum() const noexcept
        {
            return state & (kMixed - 1);
        }
    };

    static constexpr std::size_t kBlock = 16;
    std::vector<Node> nodes_;
    // 値がそろった節点では、子孫の情報もraw_の値も古くてよい。
    std::vector<Value> raw_;

    static std::size_t blocks(std::size_t n) noexcept
    {
        return n / kBlock + (n % kBlock != 0);
    }

    static std::size_t left_size(std::size_t n) noexcept
    {
        // 左側の葉には常にkBlock個ずつ入る。末尾の端数は右側に置く。
        return blocks(n) / 2 * kBlock;
    }

    static std::size_t node_count(std::size_t n)
    {
        if (n > std::vector<Value>{}.max_size())
        {
            throw std::length_error("RangeAssignDivideSum: too many elements");
        }
        // 葉数は最大でもsize_tの値域の1/16。切り上げ先の2のべきとその2倍も表せる。
        return n == 0 ? 0 : 2 * std::bit_ceil(blocks(n));
    }

    static Value checked_value(std::int64_t x)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (x < 0)
        {
            throw std::invalid_argument("RangeAssignDivideSum: negative value");
        }
#endif
        return static_cast<Value>(x);
    }

    void check_range(std::size_t l, std::size_t r) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (l > r || r > size())
        {
            throw std::out_of_range("RangeAssignDivideSum: invalid range");
        }
#else
        (void)l;
        (void)r;
#endif
    }

    // 和は2^63で打ち切る。両方が上限でも足し算をあふれさせない。
    static Value add(Value a, Value b) noexcept
    {
        return a > kTooLarge - b ? kTooLarge : a + b;
    }

    static Value product(Value x, std::size_t n) noexcept
    {
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        const auto p = static_cast<__uint128_t>(x) * n;
        return p < kTooLarge ? static_cast<Value>(p) : kTooLarge;
#else
        if (x != 0 && n > (kTooLarge - 1) / x)
        {
            return kTooLarge;
        }
        return x * n;
#endif
    }

    void fill(std::size_t p, std::size_t n, Value x) noexcept
    {
        nodes_[p] = {product(x, n), x};
    }

    // 長さkBlock以下の葉は要素を直接走査する。
    static Node summarize(std::span<const Value> a) noexcept
    {
        Value low = a.front(), high = a.front(), sum = 0;
        for (Value x : a)
        {
            low = std::min(low, x);
            high = std::max(high, x);
            sum = add(sum, x);
        }
        return {sum, low == high ? high : kMixed | high};
    }

    // 根は1番。子がともに同じ値で一様なときだけ親も一様になる。
    void pull(std::size_t p) noexcept
    {
        const Node &a = nodes_[2 * p];
        const Node &b = nodes_[2 * p + 1];
        const auto state = a.state == b.state ? a.state : kMixed | std::max(a.maximum(), b.maximum());
        nodes_[p] = {add(a.sum, b.sum), state};
    }

    void build(std::size_t p, std::span<const Value> a) noexcept
    {
        if (a.size() <= kBlock)
        {
            nodes_[p] = summarize(a);
            return;
        }
        const auto half = left_size(a.size());
        build(2 * p, a.first(half));
        build(2 * p + 1, a.subspan(half));
        pull(p);
    }

    static void divide_leaf(std::span<Value> a, Value d) noexcept
    {
        if (std::has_single_bit(d))
        {
            const auto shift = std::countr_zero(d);
            for (auto &x : a)
            {
                x >>= shift;
            }
        }
        else
        {
            for (auto &x : a)
            {
                x /= d;
            }
        }
    }

    // [l,r)は節点の左端を0とする空でない区間。
    template <bool Divide>
    void update(std::size_t p, std::span<Value> a, std::size_t l, std::size_t r, Value x) noexcept
    {
        const Node &node = nodes_[p];
        if (l == 0 && r == a.size())
        {
            if constexpr (!Divide)
            {
                fill(p, a.size(), x);
                return;
            }
            else if (node.same())
            {
                fill(p, a.size(), node.state / x);
                return;
            }
            else if (node.maximum() < x)
            {
                fill(p, a.size(), 0);
                return;
            }
        }
        // 部分更新でも、全て0の区間の除算や、同じ値の代入は不要。
        if (node.state == (Divide ? 0 : x))
        {
            return;
        }
        if (a.size() <= kBlock)
        {
            if (node.same())
            {
                // 一様な葉の一部だけが変わる。変更前後の2値だけで和と最大値を求める。
                const Value old = node.state;
                const Value next = Divide ? old / x : x;
                std::fill(a.begin(), a.end(), old);
                std::fill(a.begin() + l, a.begin() + r, next);
                const auto count = r - l;
                nodes_[p] = {add(product(old, a.size() - count), product(next, count)), kMixed | std::max(old, next)};
                return;
            }
            if constexpr (Divide)
            {
                divide_leaf(a.subspan(l, r - l), x);
            }
            else
            {
                std::fill(a.begin() + l, a.begin() + r, x);
            }
            nodes_[p] = summarize(a);
            return;
        }
        const auto half = left_size(a.size());
        if (node.same())
        {
            fill(2 * p, half, node.state);
            fill(2 * p + 1, a.size() - half, node.state);
        }
        if (l < half)
        {
            update<Divide>(2 * p, a.first(half), l, std::min(r, half), x);
        }
        if (r > half)
        {
            update<Divide>(2 * p + 1, a.subspan(half), std::max(l, half) - half, r - half, x);
        }
        pull(p);
    }

    Value scan(std::size_t l, std::size_t r) const noexcept
    {
        Value sum = 0;
        for (auto i = l; i < r; ++i)
        {
            sum = add(sum, raw_[i]);
        }
        return sum;
    }

    // 端をそろえた部分和。反対側の子へ進むときは手前の子の和を足す。
    template <bool Prefix>
    Value boundary_sum(std::size_t p, std::size_t l, std::size_t r, std::size_t count) const noexcept
    {
        Value sum = 0;
        for (;;)
        {
            const Node &node = nodes_[p];
            if (count == r - l)
            {
                return add(sum, node.sum);
            }
            if (node.same())
            {
                return add(sum, product(node.state, count));
            }
            if (r - l <= kBlock)
            {
                return add(sum, Prefix ? scan(l, l + count) : scan(r - count, r));
            }
            const auto mid = l + left_size(r - l);
            const auto width = Prefix ? mid - l : r - mid;
            const bool beyond = count > width;
            if (beyond)
            {
                const auto child = Prefix ? 2 * p : 2 * p + 1;
                sum = add(sum, nodes_[child].sum);
                count -= width;
            }
            const bool right = Prefix ? beyond : !beyond;
            p = 2 * p + right;
            l = right ? mid : l;
            r = right ? r : mid;
        }
    }

    Value read(std::size_t l, std::size_t r) const noexcept
    {
        std::size_t p = 1, first = 0, last = size();
        for (;;)
        {
            const Node &node = nodes_[p];
            if (node.same())
            {
                return product(node.state, r - l);
            }
            if (last - first <= kBlock)
            {
                return scan(l, r);
            }
            const auto mid = first + left_size(last - first);
            const bool right = l >= mid;
            // lとr-1の属する子が分かれたら、左の末尾と右の先頭を足す。
            if (right != (r > mid))
            {
                return add(boundary_sum<false>(2 * p, first, mid, mid - l), boundary_sum<true>(2 * p + 1, mid, last, r - mid));
            }
            p = 2 * p + right;
            first = right ? mid : first;
            last = right ? last : mid;
        }
    }

    void collect(std::size_t p, std::span<const Value> a, std::span<std::int64_t> out) const noexcept
    {
        const Node &node = nodes_[p];
        if (node.same())
        {
            std::fill(out.begin(), out.end(), static_cast<std::int64_t>(node.state));
            return;
        }
        if (a.size() <= kBlock)
        {
            std::copy(a.begin(), a.end(), out.begin());
            return;
        }
        const auto half = left_size(a.size());
        collect(2 * p, a.first(half), out.first(half));
        collect(2 * p + 1, a.subspan(half), out.subspan(half));
    }

    void swap(RangeAssignDivideSum &other) noexcept
    {
        raw_.swap(other.raw_);
        nodes_.swap(other.nodes_);
    }

public:
    RangeAssignDivideSum() = default;

    explicit RangeAssignDivideSum(std::size_t n, std::int64_t x = 0)
        : nodes_(node_count(n)), raw_(n)
    {
        const auto value = checked_value(x);
        if (n != 0)
        {
            fill(1, n, value);
        }
    }

    explicit RangeAssignDivideSum(std::span<const std::int64_t> a)
        : nodes_(node_count(a.size())), raw_(a.size())
    {
        if (!empty())
        {
            for (std::size_t i = 0; i < a.size(); ++i)
            {
                raw_[i] = checked_value(a[i]);
            }
            build(1, raw_);
        }
    }

    RangeAssignDivideSum(const RangeAssignDivideSum &) = default;

    RangeAssignDivideSum(RangeAssignDivideSum &&other) noexcept
    {
        swap(other);
    }

    RangeAssignDivideSum &operator=(RangeAssignDivideSum other) noexcept
    {
        swap(other);
        return *this;
    }

    std::size_t size() const noexcept
    {
        return raw_.size();
    }

    bool empty() const noexcept
    {
        return raw_.empty();
    }

    void assign(std::size_t l, std::size_t r, std::int64_t x)
    {
        check_range(l, r);
        const auto value = checked_value(x);
        if (l != r)
        {
            if (r - l == size())
            {
                fill(1, size(), value);
            }
            else
            {
                update<false>(1, raw_, l, r, value);
            }
        }
    }

    void divide(std::size_t l, std::size_t r, std::int64_t d)
    {
        check_range(l, r);
        if (d <= 0)
        {
            throw std::invalid_argument("RangeAssignDivideSum: nonpositive divisor");
        }
        if (l != r && d != 1)
        {
            const auto divisor = static_cast<Value>(d);
            if (r - l == size() && nodes_[1].same())
            {
                fill(1, size(), nodes_[1].state / divisor);
            }
            else
            {
                update<true>(1, raw_, l, r, divisor);
            }
        }
    }

    std::int64_t sum(std::size_t l, std::size_t r) const
    {
        check_range(l, r);
        if (l == r)
        {
            return 0;
        }
        const auto result = r - l == size() ? nodes_[1].sum : read(l, r);
        if (result == kTooLarge)
        {
            throw std::overflow_error("RangeAssignDivideSum: sum exceeds int64_t");
        }
        return static_cast<std::int64_t>(result);
    }

    std::int64_t get(std::size_t i) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= size())
        {
            throw std::out_of_range("RangeAssignDivideSum: invalid index");
        }
#endif
        return static_cast<std::int64_t>(read(i, i + 1));
    }

    std::vector<std::int64_t> values() const
    {
        std::vector<std::int64_t> out(size());
        if (!empty())
        {
            collect(1, raw_, out);
        }
        return out;
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
