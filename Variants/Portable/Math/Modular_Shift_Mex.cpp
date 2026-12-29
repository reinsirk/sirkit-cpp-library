// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Modular_Shift_Mex.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/modular_shift_mex.md
// 参考（円環上の連続区間と床関数和による差分）: https://atcoder.jp/contests/abc465/editorial/22561
//
// API一覧
// ModularShiftMex(count, modulus, step, start=0) は空集合を作る。count と法 m=modulus は uint32_t、step と start は負の値も扱う int64_t。
// insert(value) と erase(value) は [0,m) の値を追加・削除し、集合が変われば true を返す。重複は保持しない。
// sum() は k=0,...,count-1 で集合の全要素を start+step*k だけ法 m でずらしたときの mex の総和を uint64_t で正確に返す。
// mex_at(k) は時刻 k の mex を返す。k は count 以上も含む任意の uint32_t。
// contains(value) はずらす前の集合に value があれば true を返す。
// 直線上の占有区間数を r とする。追加・削除は O(log(r+2)+log(m+1)) 時間、mex_at と contains は O(log(r+2)) 時間。
// 初期化、sum、size（要素数）、empty（空判定）は O(1) 時間。clear（空集合に戻す）とコピー構築は O(r+1) 時間。領域は O(r+1)。
// 移動元は同じ設定の空集合。自己代入では内容を保つ。法0は std::invalid_argument、範囲外の値は std::out_of_range。
//
// [同梱のFloor Sum]
// sum_floor_linear(n,m,a,b): i=0..n-1 の floor((a*i+b)/m) の総和。a,bは負でもよい。
// 0<=n<2^32、1<=m<2^32。ACLと同じく結果は2^64を法とする符号付き64ビット値。
// min_of_mod_of_linear(n,m,a,b): i=0..n-1 の (a*i+b) mod m の最小値。1<=n<2^32。
// 両方ともO(log(m+1))時間・O(1)領域。検査有効時、n,mが範囲外ならstd::invalid_argument。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <type_traits>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_FLOOR_SUM_DEFINED
#define SIRKIT_FLOOR_SUM_DEFINED

inline std::int64_t sum_floor_linear(std::int64_t n, std::int64_t m, std::int64_t a, std::int64_t b)
{
#ifndef SKIP_RUNTIME_CHECKS
    constexpr std::int64_t kLimit = std::int64_t{1} << 32;
    if (n < 0 || n >= kLimit || m <= 0 || m >= kLimit)
    {
        throw std::invalid_argument("sum_floor_linear: n or m");
    }
#endif
    if (n == 0)
    {
        return 0;
    }
    const auto count = static_cast<std::uint64_t>(n);
    const auto triangular = count * (count - 1) / 2;
    std::uint64_t sum = 0;
    if (a < 0)
    {
        const auto remainder = a % m;
        const auto quotient = a / m;
        sum += triangular * static_cast<std::uint64_t>(quotient - (remainder != 0));
        a = remainder == 0 ? 0 : remainder + m;
    }
    if (b < 0)
    {
        const auto remainder = b % m;
        const auto quotient = b / m;
        sum += count * static_cast<std::uint64_t>(quotient - (remainder != 0));
        b = remainder == 0 ? 0 : remainder + m;
    }
    auto length = count;
    auto modulus = static_cast<std::uint64_t>(m);
    auto slope = static_cast<std::uint64_t>(a);
    auto offset = static_cast<std::uint64_t>(b);
    while (true)
    {
        if (slope >= modulus)
        {
            sum += (length * (length - 1) / 2) * (slope / modulus);
            slope %= modulus;
        }
        if (offset >= modulus)
        {
            sum += length * (offset / modulus);
            offset %= modulus;
        }
        const auto limit = slope * length + offset;
        if (limit < modulus)
        {
            break;
        }
        length = limit / modulus; // 格子点を横方向から数え直す。
        offset = limit % modulus;
        std::swap(modulus, slope);
    }
    return std::bit_cast<std::int64_t>(sum);
}

inline std::int64_t min_of_mod_of_linear(std::int64_t n, std::int64_t m, std::int64_t a, std::int64_t b)
{
#ifndef SKIP_RUNTIME_CHECKS
    constexpr std::int64_t kLimit = std::int64_t{1} << 32;
    if (n <= 0 || n >= kLimit || m <= 0 || m >= kLimit)
    {
        throw std::invalid_argument("min_of_mod_of_linear: n or m");
    }
#endif
    const auto normalize = [](std::int64_t x, std::int64_t modulus)
    {
        x %= modulus;
        return static_cast<std::uint64_t>(x < 0 ? x + modulus : x);
    };
    auto length = static_cast<std::uint64_t>(n);
    auto modulus = static_cast<std::uint64_t>(m);
    auto slope = normalize(a, m);
    auto offset = normalize(b, m);
    auto minimum = offset;
    while (minimum != 0 && slope != 0)
    {
        if (slope * 2 > modulus) // 逆から走査して次の法を半分以下にする。
        {
            offset = (slope * (length - 1) + offset) % modulus;
            slope = modulus - slope;
        }
        minimum = std::min(minimum, offset);
        const auto wraps = (slope * (length - 1) + offset) / modulus;
        if (wraps == 0)
        {
            break;
        }
        const auto reverse_step = (slope - modulus % slope) % slope; // 次の法は slope。
        length = wraps;
        offset = (offset % slope + reverse_step) % slope; // y回目の折り返しは (offset - modulus*y) mod slope。
        modulus = slope;
        slope = reverse_step;
        minimum = std::min(minimum, offset);
    }
    return static_cast<std::int64_t>(minimum);
}

#endif

#ifndef SIRKIT_MODULAR_SHIFT_MEX_DEFINED
#define SIRKIT_MODULAR_SHIFT_MEX_DEFINED

class ModularShiftMex
{
    using U32 = std::uint32_t;
    using U64 = std::uint64_t;
    using I64 = std::int64_t;

    struct Progression
    {
        U32 count;
        U32 modulus;
        U32 slope;
        U32 phase;
        U64 rate = 0, initial = 0;

        // value * 2^64 / modulus を切り上げる。商を上位と下位の32ビットずつ求める。
        // value と modulus が等しければ、商は 2^64 なので下位64ビットは0になる。
        static U64 Fraction(U32 value, U32 modulus) noexcept
        {
            const U64 top = U64{value} << 32;
            const U64 bottom = ((top % modulus) << 32) + modulus - 1;
            return ((top / modulus) << 32) + bottom / modulus;
        }

        // 位置の間隔は 2^64 / modulus > 2^32。切り上げ誤差は time + 1 未満なので
        // 下位64ビットを取り、modulus を掛けた積の上位64ビットを読むと元の位置に戻る。
        U32 Target(U32 time) const noexcept
        {
            const U64 rank = initial + rate * time;
            const U64 upper = (rank >> 32) * modulus;
            const U64 lower = (U64{U32(rank)} * modulus) >> 32;
            return U32((upper + lower) >> 32);
        }

        // 0が来る位置は first + stride*j。訪れる時刻を周期で割り、Fraction と同じ目盛りで持つ。
        U32 stride = 0;
        U32 first = 0;
        U32 cycles = 0;
        U32 origin = 0;
        U64 multiplier = 0;
        U64 threshold = 0;
        U64 offset = 0;

        void Prepare() noexcept
        {
            U32 a = modulus;
            U32 b = count < 2 ? 0 : slope;
            I64 x = 0;
            I64 y = -1; // 公差に掛ける係数を、符号を反転して求める。
            while (b != 0)
            {
                const U32 q = a / b;
                const U32 r = a % b;
                a = b;
                b = r;
                const I64 next = x - q * y;
                x = y;
                y = next;
            }
            stride = a;
            rate = Fraction(modulus - slope, modulus);
            initial = Fraction(modulus - phase, modulus);
            const U32 period = modulus / a;
            cycles = count / period;
            first = (modulus - phase) % a;
            const U32 remainder = count % period;
            if (remainder != 0)
            {
                const U32 inverse = static_cast<U32>(x < 0 ? x + period : x);
                multiplier = Fraction(inverse, period);
                const auto rank = static_cast<U32>((U64{phase} + first) / a * inverse % period);
                offset = Fraction(rank, period);
                threshold = Fraction(remainder, period);
            }
        }

        // 位置と同じ誤差の評価により、切り上げた境界との比較で訪問の有無が分かる。
        U64 Rank(U32 value) const noexcept
        {
            return value * multiplier + offset;
        }

        U32 Visits(U32 value) const noexcept
        {
            if (stride != 1)
            {
                if (stride == modulus)
                {
                    return value == first ? count : 0;
                }
                if (value % stride != first)
                {
                    return 0;
                }
                value /= stride;
            }
            return cycles + (Rank(value) < threshold);
        }

        // 床関数和 F(t) のうち、境界 t によって変わる項だけを互除法の各段で評価する。
        // a を公差、m を法とする。height は n*a/m の商で、bound は余りから a を引いて負なら0とした値。
        struct Row
        {
            U32 step, height, bound;
        };
        std::vector<Row> rows{};
        U64 floor_at_origin = 0;

        U32 VariablePart(U32 value) const noexcept
        {
            const U64 shifted = U64{phase} + value;
            const bool wrapped = shifted >= modulus;
            U32 t = static_cast<U32>(shifted - (wrapped ? modulus : 0));
            U32 correction = 0;
            U32 m = modulus;
            for (const auto &[a, height, bound] : rows)
            {
                const U32 x = m - 1 - t;
                if (a >= m - a)
                {
                    t = x >= a ? x - a : x;
                    correction = (x >= a ? height : 0) - (x < bound) - correction;
                }
                else
                {
                    const U32 q = x / a;
                    t = x % a;
                    const U32 extra = (std::max(x, bound) - x + a - 1) / a;
                    correction = height * q - extra - correction;
                }
                m = a;
            }
            return (wrapped ? count : 0) + (rows.size() % 2 ? -correction : correction);
        }

        void PrepareRows()
        {
            if (!rows.empty())
            {
                return;
            }
            U32 n = count;
            U32 m = modulus;
            U32 a = slope;
            Row levels[2 * std::numeric_limits<U32>::digits]; // 互除法を2段進むと法は半分未満になる。
            U32 size = 0;
            while (n != 0 && a != 0)
            {
                const U64 top = U64{n} * a;
                const U32 height = static_cast<U32>(top / m);
                const U32 tail = static_cast<U32>(top % m);
                levels[size++] = {a, height, tail > a ? tail - a : 0};
                n = height;
                std::swap(a, m);
                a %= m;
            }
            rows.assign(levels, levels + size);
            origin = VariablePart(modulus - 1) - count; // F(phase+v) - F(phase-1) は count 以下。下位32ビットで足りる。
            floor_at_origin = static_cast<U64>(sum_floor_linear(count, modulus, slope, I64{phase} - 1));
        }

        U32 PointsBefore(U32 limit) const noexcept
        {
            return limit / stride + (limit % stride > first);
        }

        U32 RangeVisits(U32 start, U32 end)
        {
            if (stride != 1)
            {
                start = PointsBefore(start);
                end = PointsBefore(end);
            }
            const U32 length = end - start;
            U32 result = length * cycles;
            if (threshold == 0 || length == 0)
            {
                return result;
            }
            constexpr U32 kDirectLimit = 16;
            if (length <= kDirectLimit)
            {
                U64 index = Rank(start);
                const U64 delta = multiplier;
                for (U32 i = 0; i < length; ++i)
                {
                    result += index < threshold;
                    index += delta;
                }
                return result;
            }
            PrepareRows();
            const U32 last = end * stride == modulus ? origin + count : VariablePart(end * stride - 1);
            const U32 prior = start == 0 ? origin : VariablePart(start * stride - 1);
            return last - prior;
        }

        U32 LeftVisits(U32 start, U32 value, U32 end, U32 hits, U32 point)
        {
            if (value == start || hits == point)
            {
                return 0;
            }
            if (end == value + 1)
            {
                return hits - point;
            }
            if (stride == 1)
            {
                const U32 width = end - start;
                const U32 extra = hits - width * cycles;
                if (extra == 0 || extra == width)
                {
                    return (value - start) * point;
                }
            }
            if (start == 0 || (end != modulus && value - start <= end - value - 1))
            {
                return RangeVisits(start, value);
            }
            return hits - point - RangeVisits(value + 1, end);
        }

        // 全体から1点を除くと各時刻のmexはその点をずらした余りになる。
        U64 MissingOne(U32 value, U32 point, U32 &left)
        {
            const U64 length = count;
            if (threshold == 0)
            {
                left = PointsBefore(value) * cycles;
                return length * (modulus - stride) / 2 + length * ((U64{phase} + value) % stride);
            }
            PrepareRows();
            const U32 through = VariablePart(value) - origin;
            left = through - point;
            const U64 linear = length * (length - 1) / 2 * slope + length * (U64{phase} + value);
            return linear - modulus * (floor_at_origin + through);
        }
    };

    // [start,end) に0が来る回数を hits とする。法の境界で区間を分ける。
    struct Run
    {
        U32 start, end, hits;
    };

    static constexpr U32 kLocalCapacity = 4;
    static constexpr U32 kBlockCapacity = 48;
    static constexpr U32 kMinimum = kBlockCapacity * 3 / 8;

    template <U32 Capacity>
    struct Block
    {
        U32 size = 0;
        Run data[Capacity]{};

        U32 Position(U32 value) const noexcept
        {
            if constexpr (Capacity == kLocalCapacity)
            {
                if (size == 0)
                {
                    return 0;
                }
            }
            if (data[size - 1].start <= value)
            {
                return size;
            }
            return Upper(data, size - 1, value);
        }

        static U32 Upper(const Run *data, U32 count, U32 value) noexcept
        {
            std::size_t position = 0; // 求める個数は position 以上、position + span 以下。
            for (U32 span = count; span != 0; span >>= 1)
            {
                const auto next = position + (span + 1) / 2;
                position = data[next - 1].start <= value ? next : position;
            }
            return U32(position);
        }

        const Run *Containing(U32 value) const noexcept
        {
            if constexpr (Capacity == kLocalCapacity)
            {
                if (size == 0)
                {
                    return nullptr;
                }
            }
            // 先頭より左なら先頭の区間を候補にし、後で範囲外と判定する。
            const auto &run = data[Upper(data + 1, size - 1, value)];
            return U32(value - run.start) < run.end - run.start ? &run : nullptr;
        }

        Run *Add(U32 i, Run run)
        {
            if (i < size)
            {
                std::move_backward(data + i, data + size, data + size + 1);
            }
            ++size;
            data[i] = run;
            return data + i;
        }

        void Remove(U32 i)
        {
            if (i + 1 < size)
            {
                std::move(data + i + 1, data + size, data + i);
            }
            --size;
        }
    };

    // 左端のキーは0。それ以外のキーは左隣の末尾区間の終点より大きく、先頭区間の始点以下。
    // キーを降順に並べると lower_bound(value) で value 以下の最大のキーが見つかる。
    using Blocks = std::map<U32, Block<kBlockCapacity>, std::greater<U32>>;
    using Iterator = Blocks::iterator;

    // キーの範囲を等幅に区切り、空でない区画には最大のキーの反復子を置く。
    // 区画外や、候補を2個調べても答えが決まらない場合は辞書で検索する。
    struct Directory
    {
        static constexpr U32 kBits = 13;
        static constexpr U32 kSlots = 1u << kBits;
        static constexpr U32 kMinBlocks = 512;
        U32 shift, base;
        U64 mask[kSlots / 64]{};
        Iterator top[kSlots];
        U32 frequency[kSlots / 64]{}; // 64区画ごとのキーの総数。

        Directory(Blocks &blocks, U32 modulus)
        {
            // 最初のキーは常に0なので、実際の先頭区間と最後のキーから幅を決める。
            const U32 lower = blocks.rbegin()->second.data[0].start;
            const U32 upper = blocks.begin()->first;
            const U32 bits = std::min(U32(std::bit_width(upper - lower)) + 3U, U32(std::bit_width(modulus - 1)));
            shift = std::max(kBits, bits) - kBits;
            const U64 width = U64{kSlots} << shift;
            base = (modulus <= width || lower <= width / 2) ? 0 : U32(std::min<U64>(modulus - width, lower - width / 2));
            for (auto it = blocks.begin(); it != blocks.end(); ++it)
            {
                Register(it);
            }
        }

        U32 Bucket(U32 value) const noexcept
        {
            // base > 0 のときは base + 幅 <= modulus。左側の値も減算で区画外になる。
            return U32(value - base) >> shift;
        }

        void Register(Iterator it) noexcept
        {
            const U32 i = Bucket(it->first);
            if (i < kSlots)
            {
                const U64 bit = U64{1} << (i % 64);
                auto &entry = mask[i / 64];
                ++frequency[i / 64];
                if ((entry & bit) == 0 || top[i]->first < it->first)
                {
                    entry |= bit;
                    top[i] = it;
                }
            }
        }

        void Forget(Iterator it) noexcept
        {
            const U32 i = Bucket(it->first);
            if (i >= kSlots)
            {
                return;
            }
            --frequency[i / 64];
            if (top[i] != it)
            {
                return;
            }
            // キー0は付け替えも削除もしないので、降順の次のキーが必ずある。
            const auto lower = std::next(it);
            if (Bucket(lower->first) == i)
            {
                top[i] = lower;
            }
            else
            {
                mask[i / 64] &= ~(U64{1} << (i % 64));
            }
        }

        template <class Map>
        auto Find(Map &blocks, U32 value) const -> decltype(blocks.begin())
        {
            const U32 i = Bucket(value);
            // 作成後にキーが集中した範囲では、索引を経由せずに辞書を引く。
            if (i < kSlots && frequency[i / 64] <= 192)
            {
                const U64 bit = U64{1} << (i % 64);
                const U64 earlier = mask[i / 64] & (bit | (bit - 1));
                if (earlier != 0)
                {
                    // この区画と、その左にある同じ64区画内で、最後に現れるキーを調べる。
                    auto it = top[(i & ~63u) + U32(std::bit_width(earlier) - 1)];
                    // value < it->first なら it はキー0ではなく、次のキーがある。
                    if (value >= it->first || value >= (++it)->first)
                    {
                        return it;
                    }
                }
            }
            return blocks.end();
        }
    };

public:
    ModularShiftMex(std::uint32_t count, std::uint32_t modulus, std::int64_t step, std::int64_t start = 0)
        : progression_{count, modulus, Normalize(step, modulus), Normalize(start, modulus)}
    {
    }

    ModularShiftMex(const ModularShiftMex &other)
        : progression_(other.progression_), local_(other.local_), size_(other.size_), blocks_(other.blocks_), total_(other.total_), directory_attempted_(other.directory_attempted_)
    {
        // 辞書の反復子はコピー先で取り直す。
        if (other.directory_)
        {
            directory_ = std::make_unique<Directory>(blocks_, progression_.modulus);
        }
    }

    ModularShiftMex(ModularShiftMex &&other) noexcept(std::is_nothrow_default_constructible_v<Blocks>)
        : progression_{other.progression_.count, other.progression_.modulus, other.progression_.slope, other.progression_.phase}
    {
        Swap(other);
    }

    ModularShiftMex &operator=(ModularShiftMex other) noexcept
    {
        Swap(other);
        return *this;
    }

    [[nodiscard]] std::uint64_t sum() const noexcept
    {
        return total_;
    }

    [[nodiscard]] std::uint32_t size() const noexcept
    {
        return size_;
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return size_ == 0;
    }

    [[nodiscard]] bool contains(std::uint32_t value) const
    {
        Check(value);
        if (!blocks_.empty())
        {
            return FindBlock(blocks_, value)->second.Containing(value) != nullptr;
        }
        if (WrappedRun())
        {
            const U32 end = local_.data[0].end;
            return U32(value - end) >= local_.data[1].start - end;
        }
        return local_.Containing(value) != nullptr;
    }

    [[nodiscard]] std::uint32_t mex_at(std::uint32_t k) const noexcept
    {
        const auto modulus = progression_.modulus;
        if (size_ == modulus)
        {
            return modulus;
        }
        const U32 target = progression_.Target(k);
        if (WrappedRun())
        {
            const U32 end = local_.data[0].end;
            const U32 distance = U32(end - target + (target > end ? modulus : 0));
            return distance <= size_ ? distance : 0;
        }
        const auto *run = Containing(target);
        return run ? Length(target, run->end) : 0;
    }

    void clear() noexcept
    {
        directory_.reset();
        directory_attempted_ = false;
        blocks_.clear();
        local_.size = 0;
        size_ = 0;
        total_ = 0;
    }

    bool insert(std::uint32_t value)
    {
        Check(value);
        if (blocks_.empty())
        {
            return InsertAt(value, local_, blocks_.end());
        }
        const auto node = FindBlock(blocks_, value);
        return InsertAt(value, node->second, node);
    }

    bool erase(std::uint32_t value)
    {
        Check(value);
        if (blocks_.empty())
        {
            return EraseAt(value, local_, blocks_.end());
        }
        const auto node = FindBlock(blocks_, value);
        return EraseAt(value, node->second, node);
    }

private:
    void Swap(ModularShiftMex &other) noexcept
    {
        std::swap(progression_, other.progression_);
        std::swap(local_, other.local_);
        blocks_.swap(other.blocks_);
        directory_.swap(other.directory_);
        std::swap(directory_attempted_, other.directory_attempted_);
        std::swap(size_, other.size_);
        std::swap(total_, other.total_);
    }

    static U32 Normalize(I64 value, U32 modulus)
    {
        if (modulus == 0)
        {
            throw std::invalid_argument("ModularShiftMex: zero modulus");
        }
        const auto remainder = value % static_cast<I64>(modulus);
        return static_cast<U32>(remainder < 0 ? remainder + modulus : remainder);
    }

    void Check(U32 value) const
    {
        if (value >= progression_.modulus)
        {
            throw std::out_of_range("ModularShiftMex: residue outside modulus");
        }
    }

    template <class Map>
    auto FindBlock(Map &blocks, U32 value) const -> decltype(blocks.begin())
    {
        if (value >= blocks.begin()->first)
        {
            return blocks.begin();
        }
        if (directory_)
        {
            const auto it = directory_->Find(blocks, value);
            if (it != blocks.end())
            {
                return it;
            }
        }
        return blocks.lower_bound(value);
    }

    const Run *Containing(U32 value) const noexcept
    {
        return blocks_.empty() ? local_.Containing(value) : FindBlock(blocks_, value)->second.Containing(value);
    }

    template <U32 Capacity>
    Run *Add(Block<Capacity> &block, Iterator node, U32 i, Run run)
    {
        return block.size < Capacity ? block.Add(i, run) : AddFull(node, i, run);
    }

    // 両端に追加し続けるときは、追加する側のブロックに空きを多く残す。
    Run *AddFull(Iterator node, U32 i, Run run)
    {
        if (node == blocks_.end())
        {
            node = blocks_.try_emplace(node, 0);
            std::copy_n(local_.data, kLocalCapacity, node->second.data);
            node->second.size = kLocalCapacity;
            return node->second.Add(i, run);
        }
        auto &block = node->second;
        U32 mid = kBlockCapacity / 2;
        if (node == blocks_.begin() && i == kBlockCapacity)
        {
            mid = kBlockCapacity - 1;
        }
        else if (node->first == 0 && i == 0)
        {
            mid = 1;
        }
        // 区画が埋まらず索引を見送った場合も、ブロック数が半減するまで試し直さない。
        if (!directory_attempted_ && blocks_.size() == Directory::kMinBlocks)
        {
            auto cache = std::make_unique<Directory>(blocks_, progression_.modulus);
            directory_attempted_ = true;
            U32 occupied = 0;
            for (U64 mask : cache->mask)
            {
                occupied += U32(std::popcount(mask));
            }
            if (occupied >= 3 * Directory::kMinBlocks / 4)
            {
                directory_ = std::move(cache);
            }
        }
        auto added = blocks_.try_emplace(node, block.data[mid].start);
        if (directory_)
        {
            directory_->Register(added);
        }
        auto &right = added->second;
        std::copy_n(block.data + mid, kBlockCapacity - mid, right.data);
        right.size = kBlockCapacity - mid;
        block.size = mid;
        if (i > mid)
        {
            return right.Add(i - mid, run);
        }
        return block.Add(i, run);
    }

    void Rekey(Iterator it)
    {
        if (directory_)
        {
            directory_->Forget(it);
        }
        auto hint = std::next(it);
        auto node = blocks_.extract(it);
        node.key() = node.mapped().data[0].start;
        auto added = blocks_.insert(hint, std::move(node));
        if (directory_)
        {
            directory_->Register(added);
        }
    }

    void Remove(Iterator node, U32 i, bool joined = false)
    {
        auto &block = node->second;
        block.Remove(i);
        if (blocks_.size() == 1)
        {
            if (block.size <= kLocalCapacity / 2)
            {
                std::copy_n(block.data, block.size, local_.data);
                local_.size = block.size;
                blocks_.clear();
            }
            return;
        }
        if (block.size >= kMinimum)
        {
            if (joined)
            {
                Rekey(node);
            }
            return;
        }
        const auto it = node->first == 0 ? std::prev(node) : node; // 隣とまとめるか、区間数をそろえる。
        auto &left = std::next(it)->second;
        auto &right = it->second;
        const U32 total = left.size + right.size;
        if (total <= 2 * kMinimum)
        {
            std::copy_n(right.data, right.size, left.data + left.size);
            left.size = total;
            if (directory_)
            {
                directory_->Forget(it);
            }
            if (blocks_.size() == Directory::kMinBlocks / 2)
            {
                directory_.reset();
                directory_attempted_ = false;
            }
            blocks_.erase(it);
            return;
        }
        const U32 mid = total / 2;
        if (mid < left.size)
        {
            std::move_backward(right.data, right.data + right.size, right.data + total - mid);
            std::copy_n(left.data + mid, left.size - mid, right.data);
        }
        else
        {
            std::copy_n(right.data, mid - left.size, left.data + left.size);
            std::move(right.data + mid - left.size, right.data + right.size, right.data);
        }
        left.size = mid;
        right.size = total - mid;
        Rekey(it);
    }

    const Run &First() const noexcept
    {
        return blocks_.empty() ? local_.data[0] : blocks_.rbegin()->second.data[0];
    }

    const Run &Last() const noexcept
    {
        if (blocks_.empty())
        {
            return local_.data[local_.size - 1];
        }
        const auto &last = blocks_.begin()->second;
        return last.data[last.size - 1];
    }

    // 全体が法の境界をまたぐ1区間なら、右端までの距離だけで mex が分かる。
    bool WrappedRun() const noexcept
    {
        return blocks_.empty() && local_.size == 2 && local_.data[0].start == 0 && local_.data[1].end == progression_.modulus;
    }

    U32 Length(U32 value, U32 end) const noexcept
    {
        U32 length = end - value;
        if (end == progression_.modulus && size_ != 0 && First().start == 0)
        {
            length += First().end;
        }
        return length;
    }

    U64 Contribution(U32 start, U32 value, U32 end, U32 left) const noexcept
    {
        if (start == 0 && size_ != 0 && Last().end == progression_.modulus)
        {
            left += Last().hits;
        }
        return left == 0 ? 0 : U64{left} * Length(value, end);
    }

    U64 AfterInsert(U32 start, U32 value, U32 end, U32 left) const noexcept
    {
        const auto modulus = progression_.modulus;
        return size_ + 1 == modulus ? U64{modulus} * progression_.count : total_ + Contribution(start, value, end, left);
    }

    template <U32 Capacity>
    bool InsertAt(U32 value, Block<Capacity> &block, Iterator node)
    {
        const U32 i = block.Position(value);
        auto *before = i ? block.data + i - 1 : nullptr;
        if (before && before->end > value)
        {
            return false;
        }
        if constexpr (Capacity == kLocalCapacity)
        {
            if (progression_.stride == 0)
            {
                progression_.Prepare();
            }
        }
        auto next = node;
        U32 j = i;
        auto *later = i < block.size ? block.data + i : nullptr;
        if constexpr (Capacity == kBlockCapacity)
        {
            if (!later && node != blocks_.begin())
            {
                next = std::prev(node);
                j = 0;
                later = next->second.data;
            }
        }
        const bool touch_left = before && before->end == value;
        const bool touch_right = later && later->start == value + 1;
        const U32 start = touch_left ? before->start : value;
        const U32 end = touch_right ? later->end : value + 1;
        const U32 left = (touch_left ? before->hits : 0) + progression_.Visits(value);
        const Run merged{start, end, left + (touch_right ? later->hits : 0)};
        const auto next_total = AfterInsert(start, value, end, left);
        if (touch_right)
        {
            if (touch_left)
            {
                *before = merged;
                if constexpr (Capacity == kLocalCapacity)
                {
                    block.Remove(j);
                }
                else
                {
                    Remove(next, j, next != node);
                }
            }
            else
            {
                *later = merged;
                if constexpr (Capacity == kBlockCapacity)
                {
                    if (next != node)
                    {
                        Rekey(next);
                    }
                }
            }
        }
        else
        {
            if (touch_left)
            {
                *before = merged;
            }
            else
            {
                Add(block, node, i, merged);
            }
            if constexpr (Capacity == kBlockCapacity)
            {
                if (next != node && next->first == value + 1)
                {
                    Rekey(next); // 区間が右隣のキーまで伸びたので、キーを次の区間の始点へ戻す。
                }
            }
        }
        ++size_;
        total_ = next_total;
        return true;
    }

    template <U32 Capacity>
    bool EraseAt(U32 value, Block<Capacity> &block, Iterator node)
    {
        const U32 i = block.Position(value);
        if (i == 0 || block.data[i - 1].end <= value)
        {
            return false;
        }
        auto *before = block.data + i - 1;
        const auto [start, end, hits] = *before;
        const U32 point = hits == 0 || end - start == 1 ? hits : progression_.Visits(value);
        const U32 next = value + 1;
        U32 left;
        U64 next_total;
        if (size_ == progression_.modulus)
        {
            next_total = progression_.MissingOne(value, point, left);
        }
        else
        {
            left = progression_.LeftVisits(start, value, end, hits, point);
            next_total = total_ - Contribution(start, value, end, left + point);
        }
        const Run right{next, end, hits - left - point};
        if (start == value)
        {
            if (end != next)
            {
                *before = right;
            }
            else if constexpr (Capacity == kLocalCapacity)
            {
                block.Remove(i - 1);
            }
            else
            {
                Remove(node, i - 1);
            }
        }
        else
        {
            if (end != next)
            {
                before = Add(block, node, i, right) - 1; // ブロックが分かれても左右の区間は隣り合う。
            }
            *before = {start, value, left};
        }
        --size_;
        total_ = next_total;
        return true;
    }

    Progression progression_;
    Block<kLocalCapacity> local_;
    U32 size_ = 0;
    Blocks blocks_;
    U64 total_ = 0;
    std::unique_ptr<Directory> directory_;
    bool directory_attempted_ = false;
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
