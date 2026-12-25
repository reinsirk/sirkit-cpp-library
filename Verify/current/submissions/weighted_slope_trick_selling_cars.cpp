#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 1068afb77c14dff20ad449d5ac22a288bc149806bea0495f98ef03d629442079
// Verify: https://yukicoder.me/problems/no/1467
// Submission: https://yukicoder.me/submissions/1208417

// Library: DataStructure/Weighted_Slope_Trick.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（重み付き折点による表現）: https://nyaannyaan.github.io/library/data-structure/slope-trick-weighted.hpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/weighted_slope_trick.md
//
// API一覧
// WeightedSlopeTrick() は凸区分線形関数 f=0 で始まる。格納する折点と重みの組を K 個とする。
// add_left_hinge(a,w=1) は w*max(a-x,0)、add_right_hinge(a,w=1) は w*max(x-a,0) を加える。
// add_abs(a,w=1) は w*|x-a| を加える。いずれも C 組の重みを移すとき償却 O((C+1)log(K+2)) 時間。
// add_constant(c) は定数加算。min_value() は最小値、argmin() は最小点の閉区間を返す。
// 区間に限りがなければ、その側の端は nullopt。定数加算と最小値、最小区間の取得は O(1) 時間。
// shift(a) は f(x-a)、shift(a,b) は min_{x-b<=y<=x-a} f(y) に変える。a<=b。ともに O(1) 時間。
// clear_left() は min_{x<=y} f(y)、clear_right() は min_{y<=x} f(y) に変える。D 組消すと O(D+1) 時間。
// eval(x) は f(x) を返す。正の項が A 個なら O(A+1) 時間、最悪 O(K+1) 時間。追加領域は O(1)。
// prepare_eval() は O(K+1) 時間・領域で独立した索引を作る。Evaluator::eval(x) は O(log(K+2)) 時間。
// 重みは uint64_t、座標と値は int64_t。整数の範囲を超えたり確保に失敗したりしても更新前の関数を保つ。
// SKIP_RUNTIME_CHECKS で省くのは shift の順序検査だけ。格納領域は K の過去最大値に比例する。
// コピーは O(K+1) 時間。ムーブと swap は O(1) 時間。WeightedSlopeTrick の移動元は f=0 に戻る。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
#include <immintrin.h>
#endif


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_WEIGHTED_SLOPE_TRICK_DEFINED
#define SIRKIT_WEIGHTED_SLOPE_TRICK_DEFINED

class WeightedSlopeTrick
{
    using Value = std::int64_t;
    using Weight = std::uint64_t;

    struct Knot
    {
        // 実際の座標から、この側の移動量を引いた値を格納する。
        Value position;
        Weight weight;
    };

    struct Knots
    {
        // 先頭が最小区間の端で、opposite は反対の端。ordered なら先頭の次は末尾から読む。
        std::vector<Knot> values;
        Value opposite = 0;
        bool ordered = true;
        // total は重みの総和を kMaxWeight で打ち切る。座標と重みの積の和は下位64ビットを持つ。
        Weight total = 0, weighted_sum = 0;
    };

    static constexpr Value kMin = std::numeric_limits<Value>::min();
    static constexpr Value kMax = std::numeric_limits<Value>::max();
    static constexpr Weight kMaxWeight = std::numeric_limits<Weight>::max();
    static constexpr std::size_t kScanRatio = 128;
    static constexpr std::size_t kBatchMinimum = 16;

public:
    struct Argmin
    {
        std::optional<Value> lower, upper;
    };

    class Evaluator
    {
        friend class WeightedSlopeTrick;

        struct Entry
        {
            Value position, value;
            Weight weight;
        };

        using Side = std::vector<Entry>;
        Value minimum_;
        Side left_, right_;

        template <bool Left>
        static Side Prepare(const Knots &knots, Value shift, Value value)
        {
            Side side;
            side.reserve(knots.values.size());
            for (const auto &[key, weight] : knots.values)
            {
                side.push_back({key + shift, 0, weight});
            }
            if (knots.ordered && !side.empty())
            {
                std::reverse(side.begin() + 1, side.end());
            }
            else if (side.size() < 256)
            {
                std::sort(side.begin(), side.end(), [](const Entry &a, const Entry &b)
                {
                    return Left ? a.position > b.position : a.position < b.position;
                });
            }
            else
            {
                const auto first = side.front().position; // 先頭からの距離なら両端が int64_t の限界でも表せる。
                const auto distance = [first](Value x)
                {
                    return Left ? Distance(first, x) : Distance(x, first);
                };
                constexpr unsigned kDigitBits = 8;
                constexpr std::size_t kBuckets = 1U << kDigitBits;
                Side scratch(side.size());
                Weight span = distance(knots.opposite + shift);
                for (unsigned bit = 0; span != 0; bit += kDigitBits, span >>= kDigitBits)
                {
                    const auto digit = [&](const Entry &entry)
                    {
                        return (distance(entry.position) >> bit) & (kBuckets - 1);
                    };
                    std::array<std::size_t, kBuckets> next{};
                    for (const auto &e : side)
                    {
                        ++next[digit(e)];
                    }
                    std::size_t start = 0;
                    for (auto &count : next)
                    {
                        const auto n = count;
                        count = start;
                        start += n;
                    }
                    for (const auto &e : side)
                    {
                        scratch[next[digit(e)]++] = e;
                    }
                    side.swap(scratch);
                }
            }
            Weight prefix = 0;
            Value previous = 0;
            std::size_t kept = 0;
            for (auto &entry : side)
            {
                const Value p = entry.position;
                if (kept != 0 && !Advance(value, Left ? Distance(previous, p) : Distance(p, previous), prefix))
                {
                    break; // 直前の傾きのまま進んでも、この折点で値が上限を超える。
                }
                ++kept;
                entry.value = value;
                if (entry.weight > kMaxWeight - prefix)
                {
                    entry.weight = 0; // この位置の値は有効だが、さらに1進むとあふれることを示す。
                    break;
                }
                prefix += entry.weight;
                entry.weight = prefix;
                previous = p;
            }
            side.resize(kept);
            return side;
        }

        explicit Evaluator(const WeightedSlopeTrick &f)
            : minimum_(f.minimum_),
              left_(Prepare<true>(f.left_, f.left_shift_, f.minimum_)),
              right_(Prepare<false>(f.right_, f.right_shift_, f.minimum_))
        {
        }

        template <bool Left>
        static Value Evaluate(const Side &side, Value x)
        {
            const auto it = std::lower_bound(side.begin(), side.end(), x, [](const Entry &a, Value v)
            {
                return Left ? a.position > v : a.position < v;
            });
            const auto &entry = *(it - 1);
            if (entry.weight == 0)
            {
                ThrowValue();
            }
            return Raise(entry.value, Left ? Distance(entry.position, x) : Distance(x, entry.position), entry.weight);
        }

    public:
        Evaluator(const Evaluator &) = default;
        Evaluator(Evaluator &&) noexcept = default;
        Evaluator &operator=(Evaluator other) noexcept
        {
            std::swap(minimum_, other.minimum_);
            left_.swap(other.left_);
            right_.swap(other.right_);
            return *this;
        }

        [[nodiscard]] Value eval(Value x) const
        {
            if (!left_.empty() && left_.front().position > x)
            {
                return Evaluate<true>(left_, x);
            }
            if (!right_.empty() && right_.front().position < x)
            {
                return Evaluate<false>(right_, x);
            }
            return minimum_;
        }
    };

    [[nodiscard]] Evaluator prepare_eval() const
    {
        return Evaluator(*this);
    }

    WeightedSlopeTrick() = default;
    WeightedSlopeTrick(const WeightedSlopeTrick &) = default;
    WeightedSlopeTrick(WeightedSlopeTrick &&other) noexcept
    {
        swap(other);
    }

    WeightedSlopeTrick &operator=(WeightedSlopeTrick other) noexcept
    {
        swap(other);
        return *this;
    }

    void swap(WeightedSlopeTrick &other) noexcept
    {
        std::swap(left_, other.left_);
        std::swap(right_, other.right_);
        std::swap(lower_, other.lower_);
        std::swap(upper_, other.upper_);
        std::swap(left_shift_, other.left_shift_);
        std::swap(right_shift_, other.right_shift_);
        std::swap(minimum_, other.minimum_);
    }

    void add_left_hinge(Value x, Weight weight = 1)
    {
        AddHinges<true, false>(x, weight);
    }

    void add_right_hinge(Value x, Weight weight = 1)
    {
        AddHinges<false, true>(x, weight);
    }

    void add_abs(Value x, Weight weight = 1)
    {
        AddHinges<true, true>(x, weight);
    }

    void add_constant(Value value)
    {
        minimum_ = Add(minimum_, value);
    }

    [[nodiscard]] Value min_value() const noexcept
    {
        return minimum_;
    }

    [[nodiscard]] Argmin argmin() const noexcept
    {
        Argmin range;
        if (!left_.values.empty())
        {
            range.lower = lower_;
        }
        if (!right_.values.empty())
        {
            range.upper = upper_;
        }
        return range;
    }

    void shift(Value amount)
    {
        shift(amount, amount);
    }

    void shift(Value lower, Value upper)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (lower > upper)
        {
            throw std::invalid_argument("WeightedSlopeTrick: invalid shift interval");
        }
#endif
        if (left_.values.empty() && right_.values.empty())
        {
            return;
        }
        ApplyShift(lower, upper);
    }

    void clear_left() noexcept
    {
        left_ = Knots{};
        left_shift_ = 0;
        lower_ = kMin;
    }

    void clear_right() noexcept
    {
        right_ = Knots{};
        right_shift_ = 0;
        upper_ = kMax;
    }

#if defined(__GNUC__) || defined(__clang__)
    [[gnu::always_inline]]
#endif
    [[nodiscard]] Value eval(Value x) const
    {
        if (x < lower_)
        {
            if (left_.values.size() == 1)
            {
                return Raise(minimum_, Distance(lower_, x), left_.values.front().weight);
            }
            return Evaluate<true>(left_, left_shift_, x);
        }
        if (x > upper_)
        {
            if (right_.values.size() == 1)
            {
                return Raise(minimum_, Distance(x, upper_), right_.values.front().weight);
            }
            return Evaluate<false>(right_, right_shift_, x);
        }
        return minimum_;
    }

private:
    Knots left_, right_;
    Value left_shift_ = 0, minimum_ = 0, right_shift_ = 0;
    // 空の側には、整数の照会位置が超えられない端を置く。有無は配列の空判定で区別する。
    Value lower_ = kMin, upper_ = kMax;

    [[noreturn]] static void ThrowValue()
    {
        throw std::overflow_error("WeightedSlopeTrick: value out of range");
    }

    [[noreturn]] static void ThrowAddition()
    {
        throw std::overflow_error("WeightedSlopeTrick: addition out of range");
    }

    [[noreturn]] static void ThrowKey()
    {
        throw std::overflow_error("WeightedSlopeTrick: key out of range");
    }

    [[nodiscard]] static Value Add(Value a, Value b)
    {
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        Value result;
        if (__builtin_add_overflow(a, b, &result))
        {
            ThrowAddition();
        }
        return result;
#else
        if ((b > 0 && a > kMax - b) || (b < 0 && a < kMin - b))
        {
            ThrowAddition();
        }
        return a + b;
#endif
    }

    [[nodiscard]] static Value ToKey(Value position, Value shift)
    {
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        Value result;
        if (__builtin_sub_overflow(position, shift, &result))
        {
            ThrowKey();
        }
        return result;
#else
        if ((shift > 0 && position < kMin + shift) || (shift < 0 && position > kMax + shift))
        {
            ThrowKey();
        }
        return position - shift;
#endif
    }

    [[nodiscard]] static Weight Distance(Value high, Value low) noexcept
    {
        return static_cast<Weight>(high) - static_cast<Weight>(low);
    }

    [[nodiscard]] static bool Advance(Value &base, Weight distance, Weight weight) noexcept
    {
        const Weight room = Distance(kMax, base);
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        __extension__ using Wide = unsigned __int128;
        const Wide rise = static_cast<Wide>(distance) * weight;
        if (rise > room)
#else
        if (distance > room / weight)
#endif
        {
            return false;
        }
        base = static_cast<Value>(static_cast<Weight>(base) + distance * weight);
        return true;
    }

    [[nodiscard]] static Value Raise(Value base, Weight distance, Weight weight)
    {
        if (!Advance(base, distance, weight))
        {
            ThrowValue();
        }
        return base;
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
    template <bool Left, bool Narrow = true>
    [[gnu::target("avx2")]]
    static Weight SumAvx2(const Knots &knots, Value shift, Value x) noexcept
    {
        static_assert(sizeof(Knot) == 2 * sizeof(Value));
        const auto *p = knots.values.data();
        const auto n = knots.values.size();
        std::size_t i = 0;
        const auto delta = _mm256_set1_epi64x(shift);
        const auto base = _mm256_set1_epi64x(x);
        auto total = _mm256_setzero_si256();
        for (; i + 4 <= n; i += 4)
        {
            // 4組から座標と重みを別々に取り出す。両方とも同じ順に並ぶので積の和は変わらない。
            const auto a = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(p + i));
            const auto b = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(p + i + 2));
            const auto positions = _mm256_add_epi64(_mm256_unpacklo_epi64(a, b), delta);
            const auto weights = _mm256_unpackhi_epi64(a, b);
            const auto hi = Left ? positions : base;
            const auto lo = Left ? base : positions;
            auto gaps = _mm256_sub_epi64(hi, lo);
            gaps = _mm256_and_si256(gaps, _mm256_cmpgt_epi64(hi, lo));
            total = _mm256_add_epi64(total, _mm256_mul_epu32(gaps, weights));
            if constexpr (!Narrow)
            {
                // 積の和が64ビットに収まると確認済みなので、上位32ビット同士の積は不要。
                auto high = _mm256_mul_epu32(_mm256_srli_epi64(gaps, 32), weights);
                high = _mm256_add_epi64(high, _mm256_mul_epu32(gaps, _mm256_srli_epi64(weights, 32)));
                total = _mm256_add_epi64(total, _mm256_slli_epi64(high, 32));
            }
        }
        Weight sum = static_cast<Weight>(_mm256_extract_epi64(total, 0))
                   + static_cast<Weight>(_mm256_extract_epi64(total, 1))
                   + static_cast<Weight>(_mm256_extract_epi64(total, 2))
                   + static_cast<Weight>(_mm256_extract_epi64(total, 3));
        for (; i < n; ++i)
        {
            const auto pos = p[i].position + shift;
            if (Left ? pos > x : pos < x)
            {
                sum += (Left ? Distance(pos, x) : Distance(x, pos)) * p[i].weight;
            }
        }
        return sum;
    }
#endif

    template <bool Left>
    Value SumActive(const Knots &knots, Value shift, Value x, [[maybe_unused]] Weight largest) const
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
        if (knots.values.size() >= 32 && __builtin_cpu_supports("avx2"))
        {
            const auto sum = (knots.total | largest) <= std::numeric_limits<std::uint32_t>::max()
                ? SumAvx2<Left>(knots, shift, x)
                : SumAvx2<Left, false>(knots, shift, x);
            return static_cast<Value>(static_cast<Weight>(minimum_) + sum);
        }
#endif
        Weight sum = 0;
        for (const auto &[key, weight] : knots.values)
        {
            const auto p = key + shift;
            const auto hi = Left ? p : x, lo = Left ? x : p;
            const auto gap = Distance(std::max(hi, lo), lo);
            sum += gap * weight;
        }
        return static_cast<Value>(static_cast<Weight>(minimum_) + sum);
    }

    template <bool Left, bool All>
    Value Sum(const Knots &knots, Value shift, Value x) const
    {
        const Value front = knots.values.front().position + shift;
        const Weight largest = Left ? Distance(front, x) : Distance(x, front);
        auto upper = minimum_;
        // 最も遠い折点までの距離で上から抑えられないときだけ、各項を検査する。
        if (knots.total == kMaxWeight || !Advance(upper, largest, knots.total))
        {
            Value value = minimum_;
            for (const auto &[key, weight] : knots.values)
            {
                const auto p = key + shift;
                if (All || (Left ? p > x : p < x))
                {
                    value = Raise(value, Left ? Distance(p, x) : Distance(x, p), weight);
                }
            }
            return value;
        }
        if constexpr (All)
        {
            // 全項が正なら、格納した座標の重み付き和に移動量と照会位置の補正を加える。
            const auto total = knots.weighted_sum + (static_cast<Weight>(shift) - static_cast<Weight>(x)) * knots.total;
            return static_cast<Value>(static_cast<Weight>(minimum_) + (Left ? total : -total));
        }
        else
        {
            return SumActive<Left>(knots, shift, x, largest);
        }
    }

    template <bool Left>
#if defined(__GNUC__) || defined(__clang__)
    [[gnu::noinline]]
#endif
    Value Evaluate(const Knots &knots, Value shift, Value x) const
    {
        Value value = minimum_;
        if (Left ? knots.opposite + shift > x : knots.opposite + shift < x)
        {
            return Sum<Left, true>(knots, shift, x);
        }
        if (knots.ordered)
        {
            const Knot first = knots.values.front();
            const Value front = first.position + shift;
            value = Raise(value, Left ? Distance(front, x) : Distance(x, front), first.weight);
            const auto end = knots.values.size() - knots.values.size() / kScanRatio;
            // values[1] は opposite と一致し、ここでは寄与しない。
            for (std::size_t i = knots.values.size(); i > 2; --i)
            {
                if (i == end)
                {
                    return Sum<Left, false>(knots, shift, x);
                }
                const auto [key, weight] = knots.values[i - 1];
                const auto p = key + shift;
                if (Left ? p <= x : p >= x)
                {
                    break;
                }
                value = Raise(value, Left ? Distance(p, x) : Distance(x, p), weight);
            }
            return value;
        }
        const auto n = knots.values.size();
        // ヒープを1始まりの添字で深さ優先にたどる。正の項が多ければ配列の走査に切り替える。
        std::size_t budget = n / kScanRatio, i = 1;
        while (budget != 0)
        {
            if (i <= n)
            {
                const auto &knot = knots.values[i - 1];
                const auto p = knot.position + shift;
                if (Left ? p > x : p < x)
                {
                    value = Raise(value, Left ? Distance(p, x) : Distance(x, p), knot.weight);
                    --budget;
                    if (i <= n / 2)
                    {
                        i *= 2;
                        continue;
                    }
                }
            }
            while (i % 2 != 0)
            {
                i /= 2;
            }
            if (i == 0)
            {
                return value;
            }
            ++i;
        }
        return Sum<Left, false>(knots, shift, x);
    }

    void ApplyShift(Value lower, Value upper)
    {
        const auto next_left = ShiftedOffset<true>(left_, left_shift_, lower);
        const auto next_right = ShiftedOffset<false>(right_, right_shift_, upper);
        left_shift_ = next_left;
        right_shift_ = next_right;
        lower_ += left_.values.empty() ? 0 : lower;
        upper_ += right_.values.empty() ? 0 : upper;
    }

    template <bool Left>
    [[nodiscard]] static Value ShiftedOffset(const Knots &knots, Value shift, Value amount)
    {
        if (knots.values.empty())
        {
            return 0;
        }
        const auto next = Add(shift, amount);
        // 正の移動量では最大の座標だけ、負の移動量では最小の座標だけを検査すればよい。
        const Value edge = (next >= 0) == Left ? knots.values.front().position : knots.opposite;
        (void)Add(edge, next);
        return next;
    }

    static void Reserve(Knots &knots, std::size_t needed)
    {
        const auto capacity = knots.values.capacity();
        if (needed > capacity)
        {
            const auto grown = std::min(knots.values.max_size(), capacity + capacity / 2 + 1);
            knots.values.reserve(std::max(needed, grown));
        }
    }

    template <bool Maximum>
    static constexpr auto Compare = [](const Knot &a, const Knot &b)
    {
        return Maximum ? a.position < b.position : a.position > b.position;
    };

    static bool CanMergeFront(const Knots &knots, Knot knot) noexcept
    {
        return !knots.values.empty() && knots.values.front().position == knot.position
               && knots.values.front().weight <= kMaxWeight - knot.weight;
    }

    static void PreparePush(Knots &knots, Knot knot)
    {
        if (knots.values.size() == knots.values.capacity() && !CanMergeFront(knots, knot))
        {
            Reserve(knots, knots.values.size() + 1);
        }
    }

    template <bool Maximum>
    static void Push(Knots &knots, Knot knot) noexcept
    {
        auto &values = knots.values;
        if (values.empty() || !Compare<Maximum>(knot, values.front()))
        {
            PushFront(knots, knot);
            return;
        }
        if (values.back().position == knot.position && values.back().weight <= kMaxWeight - knot.weight)
        {
            values.back().weight += knot.weight;
            return;
        }
        if (knots.ordered)
        {
            if (values.size() == 1 || !Compare<Maximum>(knot, values.back()))
            {
                if (values.size() == 1)
                {
                    knots.opposite = knot.position;
                }
                values.emplace_back(knot.position, knot.weight);
                return;
            }
            // 先頭に続く部分を反転すると、親子の順序がそろったヒープになる。
            std::reverse(values.begin() + 1, values.end());
            knots.ordered = false;
        }
        if (!Compare<Maximum>({knots.opposite, 0}, knot))
        {
            knots.opposite = knot.position;
            values.emplace_back(knot.position, knot.weight);
            return;
        }
        std::size_t hole = values.size();
        values.emplace_back(knot.position, knot.weight);
        while (hole > 2) // 添字1と2の親は先頭で、追加する組との順序はすでに確かめてある。
        {
            const auto parent = (hole - 1) / 2;
            if (!Compare<Maximum>(values[parent], knot))
            {
                break;
            }
            values[hole] = values[parent];
            hole = parent;
        }
        values[hole] = knot;
    }

    static void PushFront(Knots &knots, Knot knot) noexcept
    {
        auto &values = knots.values;
        if (CanMergeFront(knots, knot))
        {
            values.front().weight += knot.weight;
            return;
        }
        if (values.empty())
        {
            knots.opposite = knot.position;
            values.emplace_back(knot.position, knot.weight);
            return;
        }
        if (knots.ordered)
        {
            values.emplace_back(values.front().position, values.front().weight);
            values.front() = knot;
            return;
        }
        std::size_t pos = values.size();
        values.emplace_back(knot.position, knot.weight);
        while (pos != 0)
        {
            const auto parent = (pos - 1) / 2;
            values[pos] = values[parent];
            pos = parent;
        }
        values.front() = knot;
    }

    static Weight SaturatedAdd(Weight current, Weight more) noexcept
    {
        const auto sum = current + more;
        return sum < current ? kMaxWeight : sum;
    }

    template <bool Maximum>
    static void Replace(Knots &knots, Knot knot) noexcept
    {
        auto &values = knots.values;
        if (knots.ordered)
        {
            if (values.size() == 1 || !Compare<Maximum>(knot, values.back()))
            {
                if (values.size() == 1)
                {
                    knots.opposite = knot.position;
                }
                values.front() = knot;
                return;
            }
            values.front() = values.back();
            values.pop_back();
            Push<Maximum>(knots, knot);
            return;
        }
        if (Compare<Maximum>(knot, {knots.opposite, 0}))
        {
            knots.opposite = knot.position;
        }
        std::size_t pos = 0;
        while (pos < values.size() / 2)
        {
            std::size_t child = 2 * pos + 1;
            if (child + 1 < values.size() && Compare<Maximum>(values[child], values[child + 1]))
            {
                ++child;
            }
            if (!Compare<Maximum>(knot, values[child]))
            {
                break;
            }
            values[pos] = values[child];
            pos = child;
        }
        values[pos] = knot;
    }

    template <bool Left, bool Right>
    void AddHinges(Value x, Weight weight)
    {
        if (weight == 0)
        {
            return;
        }
        if (Right && lower_ > x)
        {
            Exchange<true>(x, weight, Left ? weight : 0);
            lower_ = left_.values.front().position + left_shift_;
            upper_ = right_.values.front().position + right_shift_;
        }
        else if (Left && upper_ < x)
        {
            Exchange<false>(x, weight, Right ? weight : 0);
            lower_ = left_.values.front().position + left_shift_;
            upper_ = right_.values.front().position + right_shift_;
        }
        else
        {
            const Knot left{Left ? ToKey(x, left_shift_) : 0, weight};
            const Knot right{Right ? ToKey(x, right_shift_) : 0, weight};
            // 片側だけを更新した状態で確保に失敗しないよう、先に両側の容量を確かめる。
            if constexpr (Left)
            {
                PreparePush(left_, left);
            }
            if constexpr (Right)
            {
                PreparePush(right_, right);
            }
            if constexpr (Left)
            {
                Push<true>(left_, left);
                left_.weighted_sum += static_cast<Weight>(left.position) * weight;
                lower_ = std::max(lower_, x);
            }
            if constexpr (Right)
            {
                Push<false>(right_, right);
                right_.weighted_sum += static_cast<Weight>(right.position) * weight;
                upper_ = std::min(upper_, x);
            }
        }
        if constexpr (Left)
        {
            left_.total = SaturatedAdd(left_.total, weight);
        }
        if constexpr (Right)
        {
            right_.total = SaturatedAdd(right_.total, weight);
        }
    }

    template <bool ToRight>
    void Exchange(Value x, Weight requested, Weight extra)
    {
        auto &donor = ToRight ? left_ : right_;
        auto &receiver = ToRight ? right_ : left_;
        const Value donor_shift = ToRight ? left_shift_ : right_shift_;
        const Value receiver_shift = ToRight ? right_shift_ : left_shift_;
        const Knot top = donor.values.front();
        const auto key = ToKey(x, donor_shift);
        // 先頭以外と交差しないかどうかは、次に取り出し得る組だけで判定できる。
        const auto isolated = [&]
        {
            const auto &values = donor.values;
            if (values.size() == 1)
            {
                return true;
            }
            const auto outside = [key](const Knot &k)
            {
                return ToRight ? k.position <= key : k.position >= key;
            };
            if (donor.ordered)
            {
                return outside(values.back());
            }
            return outside(values[1]) && (values.size() == 2 || outside(values[2]));
        };
        if (requested <= top.weight || isolated())
        {
            const auto position = top.position + donor_shift;
            const auto gap = ToRight ? Distance(position, x) : Distance(x, position);
            const Weight amount = std::min(top.weight, requested);
            const Value next = Raise(minimum_, gap, amount);
            const Knot moved{ToKey(position, receiver_shift), amount};
            const bool part = amount != top.weight;
            const bool split = extra > kMaxWeight - amount;
            const Knot added{key, split ? amount : amount + extra};
            const bool rest = requested != amount;
            const Knot tail{rest ? ToKey(x, receiver_shift) : 0, requested - amount};
            Reserve(donor, donor.values.size() + part + split);
            if (rest)
            {
                Reserve(receiver, receiver.values.size() + 2);
            }
            else
            {
                PreparePush(receiver, moved);
            }
            if (part)
            {
                donor.values.front().weight -= amount;
                Push<ToRight>(donor, added);
            }
            else
            {
                Replace<ToRight>(donor, added);
            }
            if (split)
            {
                Push<ToRight>(donor, {key, extra});
            }
            PushFront(receiver, moved);
            if (rest)
            {
                PushFront(receiver, tail);
            }
            donor.weighted_sum += static_cast<Weight>(key) * (amount + extra) - static_cast<Weight>(top.position) * amount;
            receiver.weighted_sum += static_cast<Weight>(moved.position) * amount + static_cast<Weight>(tail.position) * tail.weight;
            minimum_ = next;
            return;
        }
        // 受け手が大きすぎる場合は、ヒープ全体の作り直しを避ける。
        if (requested >= donor.total && donor.total != kMaxWeight &&
            donor.values.size() >= kBatchMinimum && donor.values.size() >= receiver.values.size() / 4 &&
            (ToRight ? donor.opposite + donor_shift > x : donor.opposite + donor_shift < x))
        {
            ExchangeAll<ToRight>(x, key, requested, extra);
            return;
        }
        ExchangeMany<ToRight>(x, key, requested, extra);
    }

    template <bool ToRight>
    void ExchangeAll(Value x, Value key, Weight requested, Weight extra)
    {
        auto &donor = ToRight ? left_ : right_;
        auto &receiver = ToRight ? right_ : left_;
        const Value donor_shift = ToRight ? left_shift_ : right_shift_;
        const Value receiver_shift = ToRight ? right_shift_ : left_shift_;
        const auto tail = requested - donor.total;
        const Value tail_key = tail != 0 ? ToKey(x, receiver_shift) : 0;
        const Value first_key = ToKey(donor.values.front().position + donor_shift, receiver_shift);
        (void)ToKey(donor.opposite + donor_shift, receiver_shift);
        const Value next = Sum<ToRight, true>(donor, donor_shift, x);
        auto &a = donor.values;
        auto &b = receiver.values;
        const bool split = extra > kMaxWeight - donor.total;
        const auto n = a.size(), m = b.size();
        const auto needed = n + m + (tail != 0);
        // 大きい配列に小さい配列の要素を足し、受け手のヒープにする。
        if (n > m)
        {
            Reserve(donor, needed);
            Reserve(receiver, 1 + split);
            if (donor_shift != receiver_shift)
            {
                for (auto &k : a)
                {
                    k.position = k.position + donor_shift - receiver_shift;
                }
            }
            a.insert(a.end(), b.begin(), b.end());
            b.clear();
            a.swap(b);
        }
        else
        {
            Reserve(donor, 1 + split);
            Reserve(receiver, needed);
            for (const auto &k : a)
            {
                b.push_back({k.position + donor_shift - receiver_shift, k.weight});
            }
            a.clear();
        }
        if (m == 0)
        {
            receiver.opposite = first_key;
        }
        if (tail != 0)
        {
            b.push_back({tail_key, tail});
        }
        std::make_heap(b.begin(), b.end(), Compare<!ToRight>);
        receiver.weighted_sum += donor.weighted_sum + (static_cast<Weight>(donor_shift) - static_cast<Weight>(receiver_shift)) * donor.total
                                 + static_cast<Weight>(tail_key) * tail;
        donor.weighted_sum = static_cast<Weight>(key) * (donor.total + extra);
        receiver.ordered = false;
        donor.ordered = true;
        donor.opposite = key;
        if (split)
        {
            a.push_back({key, donor.total});
            a.push_back({key, extra});
        }
        else
        {
            a.push_back({key, donor.total + extra});
        }
        minimum_ = next;
    }

    template <bool ToRight>
    void ExchangeMany(Value x, Value key, Weight requested, Weight extra)
    {
        auto &donor = ToRight ? left_ : right_;
        auto &receiver = ToRight ? right_ : left_;
        const Value donor_shift = ToRight ? left_shift_ : right_shift_;
        const Value receiver_shift = ToRight ? right_shift_ : left_shift_;
        auto &values = donor.values;
        const auto size = values.size();
        std::size_t kept = size;
        Weight remaining = requested, moved_sum = 0;
        Value next = minimum_;
        Knot partial{}, tail{};
        // [kept, size) に移動先の座標で退避する。重みの一部だけを移す組は確定まで変更しない。
        try
        {
            while (remaining != 0 && kept != 0)
            {
                const auto top = values.front();
                const auto position = top.position + donor_shift;
                if (ToRight ? position <= x : position >= x)
                {
                    break;
                }
                const auto amount = std::min(remaining, top.weight);
                const auto gap = ToRight ? Distance(position, x) : Distance(x, position);
                next = Raise(next, gap, amount);
                const auto moved = ToKey(position, receiver_shift);
                moved_sum += static_cast<Weight>(top.position) * amount;
                remaining -= amount;
                if (amount < top.weight)
                {
                    partial = {moved, amount};
                    break;
                }
                if (donor.ordered)
                {
                    std::swap(values.front(), values[kept - 1]);
                }
                else
                {
                    std::pop_heap(values.begin(), values.begin() + kept, Compare<ToRight>);
                }
                values[--kept].position = moved;
            }
            if (remaining != 0)
            {
                tail = {ToKey(x, receiver_shift), remaining};
            }
            Reserve(donor, kept + 1 + (requested - remaining > kMaxWeight - extra));
            Reserve(receiver, receiver.values.size() + size - kept + (partial.weight != 0) + (remaining != 0));
        }
        catch (...)
        {
            // 取り出したときと逆の順序で、元の座標に戻してから挿し直す。
            for (std::size_t i = kept; i != size; ++i)
            {
                values[i].position = values[i].position + receiver_shift - donor_shift;
                if (donor.ordered)
                {
                    std::swap(values.front(), values[i]);
                }
                else
                {
                    std::push_heap(values.begin(), values.begin() + i + 1, Compare<ToRight>);
                }
            }
            throw;
        }

        const auto count = size - kept;
        if (!receiver.ordered && count >= 4 && count >= receiver.values.size())
        {
            // 退避した列は受け手の端から順に並ぶ。元の要素の親がすべてこの列に入る。
            receiver.values.insert(receiver.values.begin(), values.begin() + kept, values.end());
        }
        else
        {
            for (std::size_t i = size; i != kept; --i)
            {
                PushFront(receiver, values[i - 1]);
            }
        }
        values.resize(kept);
        if (kept <= 1)
        {
            donor.ordered = true;
        }
        if (partial.weight != 0)
        {
            values.front().weight -= partial.weight;
            PushFront(receiver, partial);
        }
        if (remaining != 0)
        {
            PushFront(receiver, tail);
        }
        const auto moved = requested - remaining;
        donor.weighted_sum += static_cast<Weight>(key) * (moved + extra) - moved_sum;
        receiver.weighted_sum += moved_sum + (static_cast<Weight>(donor_shift) - static_cast<Weight>(receiver_shift)) * moved
                                 + static_cast<Weight>(tail.position) * remaining;
        if (extra > kMaxWeight - moved)
        {
            Push<ToRight>(donor, {key, moved});
            Push<ToRight>(donor, {key, extra});
        }
        else
        {
            Push<ToRight>(donor, {key, moved + extra});
        }
        minimum_ = next;
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>
// Verify I/O: Verify/current/common/fast_io.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef SIRKIT_VERIFY_FAST_IO_DEFINED
#define SIRKIT_VERIFY_FAST_IO_DEFINED

// VerifyInput(file=stdin): 非所有のFILEから読む。別の入力方式と混用しない。
// >> 整数: 64bit以下の十進整数を読む。検査省略時は値域内の正しい入力を前提とする。
// >> char/string: 空白を飛ばし、1文字／空白までの文字列を読む。
// >> 浮動小数点: 十進文字列を変換する。通常のCロケールで使う。
// bool / !: 直前までの読み取りが成功しているか／失敗したかを返す。
class VerifyInput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<unsigned char, buffer_size + 1> buffer_;
    std::size_t position_ = 0, size_ = 0;
    bool good_ = true;

    int peek() {
        if (position_ == size_) {
            size_ = std::fread(buffer_.data(), 1, buffer_size, file_);
            buffer_[size_] = 0; // 補充後の末尾は常に数字でない番兵。
            position_ = 0;
            if (size_ == 0) return EOF;
        }
        return buffer_[position_];
    }

    int skip_space() {
        int c;
        while ((c = peek()) != EOF && c <= ' ') ++position_;
        if (c == EOF) good_ = false;
        return c;
    }

public:
    explicit VerifyInput(std::FILE* file = stdin) : file_(file) {}
    VerifyInput(const VerifyInput&) = delete;
    VerifyInput& operator=(const VerifyInput&) = delete;

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyInput& operator>>(T& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        bool negative = false;
        if (c == '-' || c == '+') {
            negative = c == '-';
            ++position_;
            c = peek();
        }
        if (c == EOF) {
            good_ = false;
            return *this;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (c < '0' || c > '9') {
            good_ = false;
            return *this;
        }
        // 先頭の0を除けば、20桁以下の末尾直前の値はuint64_tに収まる。
        while (c == '0') {
            ++position_;
            c = peek();
        }
        std::uint64_t previous = 0;
        unsigned last_digit = 0;
        std::size_t digits = 0;
#endif
        std::uint64_t value = 0;
#ifdef SKIP_RUNTIME_CHECKS
        // バッファ末尾の番兵で内側の範囲判定を省き、数字が境界をまたぐときだけ補充する。
        for (;;) {
            const unsigned char* first = buffer_.data() + position_;
            const unsigned char* cursor = first;
            while (static_cast<unsigned>(*cursor - '0') < 10) {
                value = value * 10 + static_cast<unsigned>(*cursor - '0');
                ++cursor;
            }
            position_ += static_cast<std::size_t>(cursor - first);
            if (position_ != size_) break;
            c = peek();
            if (c == EOF) break;
        }
#else
        while (c >= '0' && c <= '9') {
            previous = value;
            last_digit = static_cast<unsigned>(c - '0');
            if (digits <= 20) ++digits;
            value = value * 10 + static_cast<unsigned>(c - '0');
            ++position_;
            c = peek();
        }
#endif
#ifndef SKIP_RUNTIME_CHECKS
        constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
        if ((c != EOF && c > ' ') || digits > 20
            || (digits == 20 && (previous > maximum / 10
                || (previous == maximum / 10 && last_digit > maximum % 10)))) {
            good_ = false;
            return *this;
        }
        std::uint64_t limit = static_cast<std::uint64_t>(std::numeric_limits<T>::max());
        if constexpr (std::is_signed_v<T>) limit += negative;
        else if (negative && value != 0) good_ = false;
        if (value > limit) good_ = false;
        if (!good_) return *this;
#endif
        if constexpr (std::is_signed_v<T>) {
            constexpr std::uint64_t minimum_magnitude =
                static_cast<std::uint64_t>(std::numeric_limits<T>::max()) + 1;
            // -(最小値)は評価せず、絶対値が最大値+1のときだけ最小値を使う。
            result = negative
                ? (value == minimum_magnitude ? std::numeric_limits<T>::min()
                                  : static_cast<T>(-static_cast<T>(value)))
                : static_cast<T>(value);
        } else result = static_cast<T>(value);
        return *this;
    }

    VerifyInput& operator>>(char& result) {
        if (!good_) return *this;
        const int c = skip_space();
        if (c != EOF) {
            result = static_cast<char>(c);
            ++position_;
        }
        return *this;
    }

    VerifyInput& operator>>(std::string& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        result.clear();
        for (;;) {
            const std::size_t first = position_;
            while (position_ < size_ && buffer_[position_] > ' ') ++position_;
            result.append(reinterpret_cast<const char*>(buffer_.data() + first), position_ - first);
            if (position_ != size_ || peek() == EOF) break;
        }
        return *this;
    }

    template<class T> requires std::is_floating_point_v<T>
    VerifyInput& operator>>(T& result) {
        std::string token;
        *this >> token;
        if (!good_) return *this;
#ifndef SKIP_RUNTIME_CHECKS
        char* end = nullptr;
        const long double value = std::strtold(token.c_str(), &end);
        if (end != token.c_str() + token.size()) good_ = false;
        else result = static_cast<T>(value);
#else
        result = static_cast<T>(std::strtold(token.c_str(), nullptr));
#endif
        return *this;
    }
};

// VerifyOutput(file=stdout): 非所有のFILEへ書く。破棄時にflushし、FILEは閉じない。
// << 整数/char/文字列/浮動小数点: 値を出力する。整数は64bit以下に対応する。
// fixed(digits): 浮動小数点を小数点以下digits桁で出力する（digits>=0）。
// flush(): バッファの内容をFILEへ渡す。bool / !で書き込み失敗を確認できる。
class VerifyOutput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<char, buffer_size> buffer_;
    std::size_t size_ = 0;
    int precision_ = 6;
    bool fixed_ = false, good_ = true;

    void write(std::string_view text) {
        while (!text.empty() && good_) {
            if (size_ == buffer_.size()) flush();
            const auto count = std::min(text.size(), buffer_.size() - size_);
            std::memcpy(buffer_.data() + size_, text.data(), count);
            size_ += count;
            text.remove_prefix(count);
        }
    }

public:
    explicit VerifyOutput(std::FILE* file = stdout) : file_(file) {}
    VerifyOutput(const VerifyOutput&) = delete;
    VerifyOutput& operator=(const VerifyOutput&) = delete;
    ~VerifyOutput() { flush(); }

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    VerifyOutput& fixed(int digits) {
        if (digits < 0) throw std::invalid_argument("negative output precision");
        fixed_ = true;
        precision_ = digits;
        return *this;
    }

    void flush() noexcept {
        std::size_t written = 0;
        while (written < size_ && good_) {
            const auto count = std::fwrite(buffer_.data() + written, 1, size_ - written, file_);
            if (count == 0) good_ = false;
            written += count;
        }
        size_ = 0;
    }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyOutput& operator<<(T value) {
        if constexpr (std::is_same_v<T, bool>) return *this << static_cast<char>('0' + value);
        else {
            constexpr std::size_t capacity = std::numeric_limits<std::uint64_t>::digits10 + 3;
            if (buffer_.size() - size_ < capacity) flush();
            if (!good_) return *this;
            const auto end = std::to_chars(buffer_.data() + size_, buffer_.data() + size_ + capacity, value).ptr;
            size_ = static_cast<std::size_t>(end - buffer_.data());
            return *this;
        }
    }

    VerifyOutput& operator<<(char value) {
        if (size_ == buffer_.size()) flush();
        if (good_) buffer_[size_++] = value;
        return *this;
    }

    VerifyOutput& operator<<(std::string_view value) { write(value); return *this; }
    VerifyOutput& operator<<(const std::string& value) { write(value); return *this; }
    VerifyOutput& operator<<(const char* value) { write(value); return *this; }

    template<class T> requires std::is_floating_point_v<T>
    VerifyOutput& operator<<(T value) {
        char local[128];
        const char* format = fixed_ ? "%.*Lf" : "%.*Lg";
        const int count = std::snprintf(local, sizeof(local), format, precision_,
                                        static_cast<long double>(value));
        if (count < 0) good_ = false;
        else if (static_cast<std::size_t>(count) < sizeof(local))
            write(std::string_view(local, static_cast<std::size_t>(count)));
        else {
            std::vector<char> text(static_cast<std::size_t>(count) + 1);
            std::snprintf(text.data(), text.size(), format, precision_, static_cast<long double>(value));
            write(std::string_view(text.data(), static_cast<std::size_t>(count)));
        }
        return *this;
    }
};

inline VerifyInput verify_in;
inline VerifyOutput verify_out;
#endif


int main()
{
    int buyers = 0, colors = 0;
    verify_in >> buyers >> colors;
    std::vector<std::pair<std::int64_t, bool>> events(buyers + colors);
    for (int i = 0; i < buyers + colors; ++i)
    {
        verify_in >> events[i].first;
        events[i].second = i < buyers;
    }
    std::sort(events.begin(), events.end());
    const auto span = events.back().first - events.front().first;
    for (int capacity = 1; capacity <= buyers; ++capacity)
    {
        WeightedSlopeTrick cost;
        // 始点の余分な在庫・不足を1個減らす費用は、色の全幅以下で補正できる。
        cost.add_abs(0, span + 1);
        auto previous = events.front().first;
        for (const auto &[position, demand] : events)
        {
            cost.add_abs(0, position - previous);
            if (demand)
            {
                cost.shift(1);
            }
            else
            {
                cost.shift(-capacity, 0);
            }
            previous = position;
        }
        verify_out << cost.eval(0) << '\n';
    }
}
