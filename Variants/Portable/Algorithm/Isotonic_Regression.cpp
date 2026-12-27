// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Isotonic_Regression.cpp
// 参考（PAVA）: https://doi.org/10.18637/jss.v102.c01
// 参考（絶対誤差と折れ点）: https://doi.org/10.4230/OASIcs.SOSA.2019.1
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/isotonic_regression.md
//
// API一覧
// isotonic_regression(values[,weights][,order]): 重み付き二乗誤差が最小になる単調な列を求める。重みの既定値は1。
// orderはIsotonicOrder::nondecreasing（非減少、既定）またはnonincreasing（非増加）。空列可。
// 入力は同じ長さの数列。いずれもint64_tに収まる整数型ならIntegerPAVA、実数を含めばPAVAを返す。
// PAVA(order), IntegerPAVA(order): 空列から開始。push(value,weight=1)で末尾に追加する。重みは正。
// PAVAは有限のlong doubleで近似。IntegerPAVAはint64_tで平均を正確に比較。各ブロックの重み和は型の範囲内。
// blocks(): 同じ推定値が続く極大な半開区間[first,last)、重み和weight、平均mean()を持つブロックの読み取り専用span。一時オブジェクトからはvector。
// 整数版の各ブロックはquotient_remainder()で床と非負の余りを返す。mean()とfitted_values()の各値はlong double。
// size(), empty(), blocks()はO(1)。pushは償却O(1)。n個の一括処理とfitted_values()はO(n+1)時間・領域。
// reserve(n)でブロック用の領域を確保。clear()で空に戻す。コピーは独立し、移動元は空になる。
// isotonic_regression_l1(values[,weights][,order]): 整数の入力を対象に重み付き絶対誤差の和を最小にする。
// IsotonicL1Result{cost,values}: 最小費用uint64_tと推定値列int64_t。費用超過はoverflow_error。
// 同点なら非減少は各位置で最小、非増加は最大の解を返す。O((n+1)log(n+2))時間、O(n+1)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ranges>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_ISOTONIC_REGRESSION_DEFINED
#define SIRKIT_ISOTONIC_REGRESSION_DEFINED

enum class IsotonicOrder
{
    nondecreasing,
    nonincreasing
};

struct IsotonicBlock
{
    std::size_t first, last;
    long double weight, value, weighted_sum;

    long double mean() const noexcept
    {
        return value;
    }
};

struct IntegerIsotonicBlock
{
    std::size_t first, last;
    std::int64_t weight;
    // 残りが負なら value は加重和。それ以外では value は床、rest は剰余。
    std::int64_t value, rest;

    std::pair<std::int64_t, std::int64_t> quotient_remainder() const noexcept
    {
        if (rest >= 0)
        {
            return {value, rest};
        }
        const auto q = value / weight, r = value % weight;
        return r >= 0 ? std::pair{q, r} : std::pair{q - 1, r + weight};
    }

    long double mean() const noexcept
    {
        if (rest < 0)
        {
            return weight == 1 ? static_cast<long double>(value) : static_cast<long double>(value) / weight;
        }
        if (rest == 0)
        {
            return static_cast<long double>(value);
        }
        if (value < 0)
        {
            return static_cast<long double>(value + 1) - static_cast<long double>(weight - rest) / weight;
        }
        return static_cast<long double>(value) + static_cast<long double>(rest) / weight;
    }
};

namespace detail
{
// 非負の積に余りを加える。呼び出し側で分子は2^127未満、商は2^64未満。
#if defined(__SIZEOF_INT128__) && (defined(__GNUC__) || defined(__clang__)) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
__extension__ using PAVAWide = unsigned __int128;

inline PAVAWide pava_product(std::uint64_t x, std::uint64_t y, std::uint64_t add = 0) noexcept
{
    return PAVAWide(x) * y + add;
}

inline std::pair<std::uint64_t, std::uint64_t> pava_divmod(PAVAWide x, std::uint64_t d) noexcept
{
    if (x <= std::numeric_limits<std::uint64_t>::max())
    {
        const auto lo = static_cast<std::uint64_t>(x);
        return {lo / d, lo % d};
    }
    return {static_cast<std::uint64_t>(x / d), static_cast<std::uint64_t>(x % d)};
}
#else
using PAVAWide = std::pair<std::uint64_t, std::uint64_t>;

inline PAVAWide pava_product(std::uint64_t x, std::uint64_t y, std::uint64_t add = 0) noexcept
{
    constexpr std::uint64_t kMask = 0xffffffff;
    const auto x0 = x & kMask, x1 = x >> 32;
    const auto y0 = y & kMask, y1 = y >> 32;
    const auto lower = x0 * y0 + (add & kMask);
    const auto middle = x1 * y0 + (lower >> 32);
    const auto upper = x0 * y1 + (middle & kMask) + (add >> 32);
    return {x1 * y1 + (middle >> 32) + (upper >> 32), (upper << 32) | (lower & kMask)};
}

inline std::pair<std::uint64_t, std::uint64_t> pava_divmod(PAVAWide x, std::uint64_t d) noexcept
{
    auto [r, lo] = x;
    if (r == 0)
    {
        return {lo / d, lo % d};
    }
    std::uint64_t q = 0;
    for (int i = 63; i >= 0; --i)
    {
        r = (r << 1) | ((lo >> i) & 1);
        if (r >= d)
        {
            r -= d;
            q |= std::uint64_t{1} << i;
        }
    }
    return {q, r};
}
#endif

inline void pava_initialize(IntegerIsotonicBlock &out, std::int64_t value)
{
#if (defined(__GNUC__) || defined(__clang__)) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
    std::int64_t product;
    if (!__builtin_mul_overflow(value, out.weight, &product))
    {
        out.value = static_cast<std::int64_t>(product);
        out.rest = -1;
        return;
    }
#else
    const auto [hi, lo] = pava_product(std::uint64_t(value), out.weight);
    const auto sign_word = hi - (value < 0 ? out.weight : 0);
    const auto sum = std::int64_t(lo);
    if (sign_word == std::uint64_t(sum >> 63))
    {
        out.value = sum;
        out.rest = -1;
        return;
    }
#endif
    out.value = value;
    out.rest = 0;
}

inline bool pava_less(const IntegerIsotonicBlock &a, const IntegerIsotonicBlock &b) noexcept
{
    if ((a.rest & b.rest) < 0)
    {
#if defined(__SIZEOF_INT128__) && (defined(__GNUC__) || defined(__clang__)) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        __extension__ using Signed = __int128;
        return Signed(a.value) * b.weight < Signed(b.value) * a.weight;
#else
        if ((a.value < 0) != (b.value < 0))
        {
            return a.value < 0;
        }
        if (a.value < 0)
        {
            return pava_product(0 - std::uint64_t(a.value), b.weight) >
                   pava_product(0 - std::uint64_t(b.value), a.weight);
        }
        return pava_product(a.value, b.weight) < pava_product(b.value, a.weight);
#endif
    }
    const auto [x, u] = a.quotient_remainder();
    const auto [y, v] = b.quotient_remainder();
    return x != y ? x < y : pava_product(u, b.weight) < pava_product(v, a.weight);
}

inline IntegerIsotonicBlock pava_merge(const IntegerIsotonicBlock &a, const IntegerIsotonicBlock &b)
{
    if (a.weight > std::numeric_limits<std::int64_t>::max() - b.weight)
    {
        throw std::overflow_error("IntegerPAVA: block weight overflow");
    }
    const auto w = a.weight + b.weight;
    if ((a.rest & b.rest) < 0)
    {
#if (defined(__GNUC__) || defined(__clang__)) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        std::int64_t sum;
        if (!__builtin_add_overflow(a.value, b.value, &sum))
#else
        const auto sum = static_cast<std::int64_t>(std::uint64_t(a.value) + std::uint64_t(b.value));
        // 同符号の2値の和で符号が反転した場合に限り、床と剰余で計算し直す。
        if (((a.value ^ sum) & (b.value ^ sum)) >= 0)
#endif
        {
            return {a.first, b.last, w, sum, -1};
        }
    }
    const auto [x, u] = a.quotient_remainder();
    const auto [y, v] = b.quotient_remainder();
    const auto r = u + v;
    if (x == y)
    {
        return {a.first, b.last, w, x, r};
    }
    const auto low = std::min(x, y), high = std::max(x, y);
    const auto dx = std::uint64_t(high) - std::uint64_t(low);
    const auto [q, rem] = pava_divmod(pava_product(dx, x < y ? b.weight : a.weight, r), w);
    return {a.first, b.last, w, static_cast<std::int64_t>(std::uint64_t(low) + q), static_cast<std::int64_t>(rem)};
}

// 加重和が表せないときは軽い側の重みの比を求め、平均同士を補間する。
// 比が0に丸まる場合は値を掛けるまで指数を分けて保つ。
inline long double pava_interpolate(long double left, long double left_weight,
                                    long double right, long double right_weight, long double total)
{
    const bool left_heavy = left_weight >= right_weight;
    const auto x = left_heavy ? left : right;
    const auto y = left_heavy ? right : left;
    const auto light = left_heavy ? right_weight : left_weight;
    const auto t = light / total;
    if (t < std::numeric_limits<long double>::min())
    {
        int ey = 0, ew = 0;
        const auto scale = std::frexp(light, &ey) / (2 * std::frexp(total, &ew));
        return x + std::ldexp(y * scale, ey - ew + 1);
    }
    return std::lerp(x, y, t);
}

inline std::size_t pava_next_size(std::size_t n)
{
    if (n == std::numeric_limits<std::size_t>::max())
    {
        throw std::length_error("PAVA: too many elements");
    }
    return n + 1;
}

template <class T>
concept IsotonicInteger = std::integral<T> && std::numeric_limits<T>::digits <= 63;

template <class Number>
class PAVAStack
{
public:
    using Block = std::conditional_t<std::is_integral_v<Number>, IntegerIsotonicBlock, IsotonicBlock>;

    explicit PAVAStack(IsotonicOrder order = IsotonicOrder::nondecreasing) : order_(order)
    {
    }
    PAVAStack(const PAVAStack &) = default;
    // ブロックの確保に失敗しても、代入先の単調性の向きは変えない。
    PAVAStack &operator=(const PAVAStack &other)
    {
        blocks_ = other.blocks_;
        order_ = other.order_;
        return *this;
    }
    PAVAStack(PAVAStack &&other) noexcept : order_(other.order_), blocks_(std::move(other.blocks_))
    {
        other.clear();
    }
    PAVAStack &operator=(PAVAStack &&other) noexcept
    {
        if (this != &other)
        {
            blocks_ = std::move(other.blocks_);
            order_ = other.order_;
            other.clear();
        }
        return *this;
    }

    std::size_t size() const noexcept
    {
        return empty() ? 0 : blocks_.back().last;
    }

    bool empty() const noexcept
    {
        return blocks_.empty();
    }

    std::span<const Block> blocks() const & noexcept
    {
        return blocks_;
    }

    std::vector<Block> blocks() && noexcept
    {
        return std::exchange(blocks_, {});
    }

    std::vector<Block> blocks() const && = delete;

    void reserve(std::size_t n)
    {
        blocks_.reserve(n);
    }

    void clear() noexcept
    {
        blocks_.clear();
    }

    template <class V, class W = int>
        requires (std::is_integral_v<Number> && !(IsotonicInteger<V> && IsotonicInteger<W>))
    void push(V, W = 1) = delete;

    void push(Number value, Number weight = 1)
        requires std::is_integral_v<Number>
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (weight <= 0)
        {
            throw std::invalid_argument("PAVA: positive weight required");
        }
#endif
        const auto n = size();
        Block tail{};
        tail.first = n;
        tail.last = pava_next_size(n);
        tail.weight = weight;
        if (!blocks_.empty() && blocks_.back().rest >= 0 &&
            (order_ == IsotonicOrder::nondecreasing ? blocks_.back().value >= value : blocks_.back().value <= value))
        {
            tail.value = value;
        }
        else
        {
            pava_initialize(tail, value);
        }
        // 併合途中で重み和があふれた場合にも、元の列は変更しない。
        auto k = blocks_.size();
        while (k != 0)
        {
            const auto &prev = blocks_[k - 1];
            if (order_ == IsotonicOrder::nondecreasing ? pava_less(prev, tail) : pava_less(tail, prev))
            {
                break;
            }
            tail = pava_merge(prev, tail);
            --k;
        }
        if (k == blocks_.size())
        {
            blocks_.push_back(tail);
        }
        else
        {
            blocks_.resize(k + 1);
            blocks_[k] = tail;
        }
    }

    // 併合の途中では平均、重み、加重和を手元で更新し、最後に1回だけ書き戻す。
    // 加重和を取っておくと、丸めた平均に重みを掛け直す誤差の蓄積を防げる。
#if __has_cpp_attribute(gnu::always_inline)
    [[gnu::always_inline]]
#endif
    void push(Number value, Number weight = 1)
        requires std::is_floating_point_v<Number>
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (!std::isfinite(value) || !std::isfinite(weight)) [[unlikely]]
        {
            throw std::invalid_argument("PAVA: finite values and weights required");
        }
        if (weight <= 0) [[unlikely]]
        {
            throw std::invalid_argument("PAVA: positive weight required");
        }
#endif
        const auto n = size();
        const auto last = pava_next_size(n);
        auto sum = value * weight;
        if (std::abs(sum) < std::numeric_limits<long double>::min() && value != 0) [[unlikely]]
        {
            sum = std::numeric_limits<long double>::quiet_NaN();
        }
        auto k = blocks_.size();
        const auto ordered = [&](long double prev) {
            return order_ == IsotonicOrder::nondecreasing ? prev < value : prev > value;
        };
        if (k == 0 || ordered(blocks_.back().value))
        {
            blocks_.emplace_back(n, last, weight, value, sum);
            return;
        }
        do
        {
            const auto &prev = blocks_[--k];
            const auto w = prev.weight + weight;
            if (!std::isfinite(w)) [[unlikely]]
            {
                throw std::overflow_error("PAVA: block weight overflow");
            }
            sum += prev.weighted_sum;
            if (std::isfinite(sum)) [[likely]]
            {
                value = order_ == IsotonicOrder::nondecreasing
                    ? std::clamp(sum / w, value, prev.value)
                    : std::clamp(sum / w, prev.value, value);
            }
            else
            {
                value = pava_interpolate(prev.value, prev.weight, value, weight, w);
            }
            weight = w;
        } while (k != 0 && !ordered(blocks_[k - 1].value));
        blocks_.erase(blocks_.begin() + k + 1, blocks_.end());
        auto &back = blocks_.back();
        back.last = last;
        back.weight = weight;
        back.value = value;
        back.weighted_sum = sum;
    }

    std::vector<long double> fitted_values() const
    {
        std::vector<long double> values;
        values.reserve(size());
        if constexpr (std::is_floating_point_v<Number>)
        {
            if (blocks_.size() == size())
            {
                for (const auto &block : blocks_)
                {
                    values.push_back(block.value);
                }
                return values;
            }
        }
        for (const auto &block : blocks_)
        {
            auto value = block.mean();
            if constexpr (std::is_integral_v<Number>)
            {
                if (!values.empty())
                {
                    value = order_ == IsotonicOrder::nondecreasing ? std::max(values.back(), value) : std::min(values.back(), value);
                }
            }
            values.insert(values.end(), block.last - block.first, value);
        }
        return values;
    }

private:
    IsotonicOrder order_;
    std::vector<Block> blocks_;
};

template <class R>
concept IsotonicInput = std::ranges::sized_range<const R> && std::ranges::forward_range<const R> &&
    (std::floating_point<std::ranges::range_value_t<const R>> ||
     IsotonicInteger<std::ranges::range_value_t<const R>>);
}

using PAVA = detail::PAVAStack<long double>;
using IntegerPAVA = detail::PAVAStack<std::int64_t>;

template <detail::IsotonicInput R>
auto isotonic_regression(const R &values, IsotonicOrder order = IsotonicOrder::nondecreasing)
{
    std::conditional_t<std::integral<std::ranges::range_value_t<const R>>, IntegerPAVA, PAVA> result(order);
    result.reserve(std::ranges::size(values));
    for (std::ranges::range_value_t<const R> x : values)
    {
        result.push(x);
    }
    return result;
}

template <detail::IsotonicInput R, detail::IsotonicInput W>
auto isotonic_regression(const R &values, const W &weights, IsotonicOrder order = IsotonicOrder::nondecreasing)
{
    const auto n = std::ranges::size(values);
#ifndef SKIP_RUNTIME_CHECKS
    if (std::cmp_not_equal(n, std::ranges::size(weights)))
    {
        throw std::invalid_argument("isotonic_regression: different input lengths");
    }
#endif
    constexpr bool exact = std::integral<std::ranges::range_value_t<const R>> && std::integral<std::ranges::range_value_t<const W>>;
    std::conditional_t<exact, IntegerPAVA, PAVA> result(order);
    result.reserve(n);
    auto it = std::ranges::begin(weights);
    for (std::ranges::range_value_t<const R> x : values)
    {
        result.push(x, static_cast<std::ranges::range_value_t<const W>>(*it));
        ++it;
    }
    return result;
}

struct IsotonicL1Result
{
    std::uint64_t cost;
    std::vector<std::int64_t> values;
};

namespace detail
{
template <class R>
concept IsotonicIntegers = IsotonicInput<R> && std::integral<std::ranges::range_value_t<const R>>;

struct IsotonicKnot
{
    std::int64_t value;
    std::uint64_t mass;

    // 同じ折れ点をまとめる。重みがあふれるときは別の要素として残す。
    bool add_if_equal(std::int64_t x, std::uint64_t w) noexcept
    {
        if (value != x || w > std::numeric_limits<std::uint64_t>::max() - mass)
        {
            return false;
        }
        mass += w;
        return true;
    }

    // 残りの重み rest をこの折れ点から取り除き、使い切ったら true を返す。
    template <bool Unit>
    bool consume(std::int64_t x, std::uint64_t &rest, std::uint64_t &cost)
    {
        std::uint64_t take = 1;
        if constexpr (!Unit)
        {
            take = std::min(rest, mass);
        }
        const auto gap = static_cast<std::uint64_t>(value) - static_cast<std::uint64_t>(x);
        if (gap > (std::numeric_limits<std::uint64_t>::max() - cost) / take)
        {
            throw std::overflow_error("isotonic_regression_l1: cost overflow");
        }
        cost += gap * take;
        rest -= take;
        mass -= take;
        return mass == 0;
    }

    bool operator<(const IsotonicKnot &other) const noexcept
    {
        return value < other.value;
    }
};

// 最大の折れ点を使い切ったときは、その位置から新しい折れ点を下ろす。
inline void isotonic_replace_max(std::vector<IsotonicKnot> &heap, IsotonicKnot next)
{
    std::size_t i = 0;
    while (i < heap.size() / 2)
    {
        auto child = 2 * i + 1;
        if (child + 1 < heap.size())
        {
            child += static_cast<std::size_t>(heap[child] < heap[child + 1]);
        }
        if (heap[child].value <= next.value)
        {
            break;
        }
        heap[i] = heap[child];
        i = child;
    }
    heap[i] = next;
}

template <bool Unit, IsotonicIntegers R, class NextWeight>
IsotonicL1Result isotonic_fit_l1(const R &values, NextWeight next_weight, IsotonicOrder order)
{
    // 非増加なら ~x = -1-x で順序を逆にする。INT64_MINも表現できる。
    const std::int64_t mask = order == IsotonicOrder::nondecreasing ? 0 : -1;
    IsotonicL1Result result{};
    const auto n = std::ranges::size(values);
    result.values.reserve(n);
    std::vector<IsotonicKnot> heap;
    if constexpr (!Unit)
    {
        heap.reserve(n);
    }
    bool active = false;
    for (std::ranges::range_value_t<const R> entry : values)
    {
        const auto x = static_cast<std::int64_t>(entry) ^ mask;
        const std::uint64_t w = next_weight();
        auto rest = w;
        if (!active)
        {
            if (result.values.empty() || result.values.back() <= x)
            {
                if constexpr (!Unit)
                {
                    if (heap.empty() || !heap.back().add_if_equal(x, w))
                    {
                        heap.push_back({x, w});
                    }
                }
                result.values.push_back(x);
                continue;
            }
            // 最初の違反より前は非減少。逆順に並べるだけで最大ヒープになる。
            if constexpr (Unit)
            {
                heap.reserve(n);
                for (auto it = result.values.rbegin(); it != result.values.rend(); ++it)
                {
                    heap.push_back({*it, 1});
                }
            }
            else
            {
                // まだ昇順なので、ここで取り除ける折れ点は末尾から直接消す。
                while (rest && !heap.empty() && heap.back().value > x)
                {
                    if (heap.back().consume<false>(x, rest, result.cost))
                    {
                        heap.pop_back();
                    }
                }
                std::reverse(heap.begin(), heap.end());
            }
            active = true;
        }
        // 末尾値を上から制限したときの最小費用の折れ点を保持する。
        // 各重みの2倍はuint64_tに収まる。全体の重み和は不要。
        // xに傾きの変化2wを足し、右からwを除く。xを加えるのは最後にまとめる。
        bool inserted = false;
        while (rest && !heap.empty() && heap.front().value > x)
        {
            if (heap.front().consume<Unit>(x, rest, result.cost))
            {
                // 末尾の値よりも小さい場合は深く下ろすことが多いため、標準の削除・挿入を使う。
                if (rest == 0 && x >= heap.back().value)
                {
                    isotonic_replace_max(heap, {x, 2 * w});
                    inserted = true;
                    break;
                }
                std::pop_heap(heap.begin(), heap.end());
                heap.pop_back();
            }
        }
        if (!inserted)
        {
            const auto weight = 2 * w - rest;
            if constexpr (!Unit)
            {
                if (!heap.empty() && (heap.front().add_if_equal(x, weight) || heap.back().add_if_equal(x, weight)))
                {
                    result.values.push_back(heap.front().value);
                    continue;
                }
            }
            heap.push_back({x, weight});
            std::push_heap(heap.begin(), heap.end());
        }
        result.values.push_back(heap.front().value);
    }
    if (!active && mask == 0)
    {
        return result;
    }
    // 各接頭辞の最小の最適末尾値を、次の値で上から抑えて復元する。
    auto bound = std::numeric_limits<std::int64_t>::max();
    for (auto it = result.values.rbegin(); it != result.values.rend(); ++it)
    {
        bound = std::min(bound, *it);
        *it = bound ^ mask;
    }
    return result;
}
}

template <detail::IsotonicIntegers R>
IsotonicL1Result isotonic_regression_l1(const R &values, IsotonicOrder order = IsotonicOrder::nondecreasing)
{
    return detail::isotonic_fit_l1<true>(values, [] { return std::uint64_t{1}; }, order);
}

template <detail::IsotonicIntegers R, detail::IsotonicIntegers W>
IsotonicL1Result isotonic_regression_l1(const R &values, const W &weights, IsotonicOrder order = IsotonicOrder::nondecreasing)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (std::cmp_not_equal(std::ranges::size(values), std::ranges::size(weights)))
    {
        throw std::invalid_argument("isotonic_regression_l1: different input lengths");
    }
#endif
    auto it = std::ranges::begin(weights);
    return detail::isotonic_fit_l1<false>(values, [&it] {
        const std::int64_t weight = static_cast<std::ranges::range_value_t<const W>>(*it);
#ifndef SKIP_RUNTIME_CHECKS
        if (weight <= 0)
        {
            throw std::invalid_argument("isotonic_regression_l1: positive weight required");
        }
#endif
        ++it;
        return static_cast<std::uint64_t>(weight);
    }, order);
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
