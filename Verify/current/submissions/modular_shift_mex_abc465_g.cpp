#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 7a499011b66ee29a795af2d714ce79774f26e8468c5e769bab94f636313d742d
// Verify: https://atcoder.jp/contests/abc465/tasks/abc465_g
// Submission: https://atcoder.jp/contests/abc465/submissions/81641133

// Library: Math/Modular_Shift_Mex.cpp
// SPDX-License-Identifier: CC0-1.0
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
#include <functional>
#include <iterator>
#include <limits>
#include <map>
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

        // 0が来る位置は first + stride*j。1周期でそこを訪れる時刻は (offset + inverse*j) mod period。
        U32 stride = 0;
        U32 first = 0;
        U32 period = 0;
        U32 cycles = 0;
        U32 remainder = 0;
        U32 inverse = 0;
        U32 offset = 0;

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
            period = modulus / a;
            cycles = count / period;
            remainder = count % period;
            first = (modulus - phase) % a;
            inverse = static_cast<U32>(x < 0 ? x + period : x);
            offset = static_cast<U32>((U64{phase} + first) / a * inverse % period);
        }

        U32 Visits(U32 value) const noexcept
        {
            if (stride != 1)
            {
                if (value % stride != first)
                {
                    return 0;
                }
                value /= stride;
            }
            return cycles + (remainder != 0 && (U64{value} * inverse + offset) % period < remainder);
        }

        // 床関数和 F(t) のうち、境界 t によって変わる項だけを互除法の各段で評価する。
        // a を公差、m を法とする。height は n*a/m の商で、bound は余りから a を引いて負なら0とした値。
        struct Row
        {
            U32 step, height, bound;
        };
        U32 origin = 0;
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
            if (remainder == 0 || length == 0)
            {
                return result;
            }
            constexpr U32 kDirectLimit = 16;
            if (length <= kDirectLimit)
            {
                U64 index = (U64{start} * inverse + offset) % period;
                for (U32 i = 0; i < length; ++i)
                {
                    result += index < remainder;
                    index += inverse;
                    if (index >= period)
                    {
                        index -= period;
                    }
                }
                return result;
            }
            PrepareRows();
            const U32 last = end == period ? origin + count : VariablePart(end * stride - 1);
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
            if (remainder == 0)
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
            if (size == 0 || data[size - 1].start <= value)
            {
                return size;
            }
            U32 position = 0; // 求める個数は position 以上、position + span 以下。
            for (U32 span = size - 1; span != 0; span >>= 1)
            {
                const U32 next = position + (span + 1) / 2;
                position = data[next - 1].start <= value ? next : position;
            }
            return position;
        }

        const Run *Containing(U32 value) const noexcept
        {
            const U32 i = Position(value);
            return i != 0 && data[i - 1].end > value ? data + i - 1 : nullptr;
        }

        Run *Add(U32 i, Run run)
        {
            std::move_backward(data + i, data + size, data + size + 1);
            ++size;
            data[i] = run;
            return data + i;
        }

        void Remove(U32 i)
        {
            std::move(data + i + 1, data + size, data + i);
            --size;
        }
    };

    // 左端のキーは0。それ以外のキーは左隣の末尾区間の終点より大きく、先頭区間の始点以下。
    // キーを降順に並べると lower_bound(value) で value 以下の最大のキーが見つかる。
    using Blocks = std::map<U32, Block<kBlockCapacity>, std::greater<U32>>;
    using Iterator = Blocks::iterator;
    struct Cursor
    {
        Iterator node;
        U32 index;
        Run *before;
    };

public:
    ModularShiftMex(std::uint32_t count, std::uint32_t modulus, std::int64_t step, std::int64_t start = 0)
        : progression_{count, modulus, Normalize(step, modulus), Normalize(start, modulus)}
    {
    }

    ModularShiftMex(const ModularShiftMex &) = default;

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
        return Containing(value) != nullptr;
    }

    [[nodiscard]] std::uint32_t mex_at(std::uint32_t k) const noexcept
    {
        const auto modulus = progression_.modulus;
        if (size_ == modulus)
        {
            return modulus;
        }
        const auto shift = (U64{k} * progression_.slope + progression_.phase) % modulus;
        const U32 target = shift == 0 ? 0 : modulus - static_cast<U32>(shift);
        const auto *run = Containing(target);
        return run ? Length(target, run->end) : 0;
    }

    void clear() noexcept
    {
        blocks_.clear();
        local_.size = 0;
        size_ = 0;
        total_ = 0;
    }

    bool insert(std::uint32_t value)
    {
        Check(value);
        const auto where = Lookup(value);
        if (where.before && where.before->end > value)
        {
            return false;
        }
        InsertAt(value, where);
        return true;
    }

    bool erase(std::uint32_t value)
    {
        Check(value);
        const auto where = Lookup(value);
        if (!where.before || where.before->end <= value)
        {
            return false;
        }
        EraseAt(value, where);
        return true;
    }

private:
    void Swap(ModularShiftMex &other) noexcept
    {
        std::swap(progression_, other.progression_);
        std::swap(local_, other.local_);
        blocks_.swap(other.blocks_);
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
    static auto FindBlock(Map &blocks, U32 value)
    {
        return value >= blocks.begin()->first ? blocks.begin() : blocks.lower_bound(value);
    }

    const Run *Containing(U32 value) const noexcept
    {
        return blocks_.empty() ? local_.Containing(value) : FindBlock(blocks_, value)->second.Containing(value);
    }

    Cursor Lookup(U32 value)
    {
        if (blocks_.empty())
        {
            const U32 i = local_.Position(value);
            return {blocks_.end(), i, i == 0 ? nullptr : local_.data + i - 1};
        }
        const auto node = FindBlock(blocks_, value);
        const U32 i = node->second.Position(value);
        return {node, i, i == 0 ? nullptr : node->second.data + i - 1};
    }

    // 両端に追加し続けるときは、追加する側のブロックに空きを多く残す。
    Run *Add(Iterator node, U32 i, Run run)
    {
        if (node == blocks_.end())
        {
            if (local_.size < kLocalCapacity)
            {
                return local_.Add(i, run);
            }
            node = blocks_.try_emplace(node, 0);
            std::copy_n(local_.data, kLocalCapacity, node->second.data);
            node->second.size = kLocalCapacity;
        }
        auto &block = node->second;
        if (block.size == kBlockCapacity)
        {
            U32 mid = kBlockCapacity / 2;
            if (node == blocks_.begin() && i == kBlockCapacity)
            {
                mid = kBlockCapacity - 1;
            }
            else if (node->first == 0 && i == 0)
            {
                mid = 1;
            }
            auto &right = blocks_.try_emplace(node, block.data[mid].start)->second;
            std::copy_n(block.data + mid, kBlockCapacity - mid, right.data);
            right.size = kBlockCapacity - mid;
            block.size = mid;
            if (i > mid)
            {
                return right.Add(i - mid, run);
            }
        }
        return block.Add(i, run);
    }

    void Rekey(Iterator it)
    {
        auto hint = std::next(it);
        auto node = blocks_.extract(it);
        node.key() = node.mapped().data[0].start;
        blocks_.insert(hint, std::move(node));
    }

    void Remove(Iterator node, U32 i, bool joined = false)
    {
        if (node == blocks_.end())
        {
            local_.Remove(i);
            return;
        }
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
        return U64{left} * Length(value, end);
    }

    void InsertAt(U32 value, Cursor where)
    {
        auto [node, i, before] = where;
        if (progression_.stride == 0)
        {
            progression_.Prepare();
        }
        auto next = node;
        U32 j = i;
        if (node != blocks_.begin() && i == node->second.size)
        {
            next = std::prev(node);
            j = 0;
        }
        auto *later = next == blocks_.end() ? (j < local_.size ? local_.data + j : nullptr)
                                            : (j < next->second.size ? next->second.data + j : nullptr);
        const bool touch_left = before && before->end == value;
        const bool touch_right = later && later->start == value + 1;
        const U32 start = touch_left ? before->start : value;
        const U32 end = touch_right ? later->end : value + 1;
        const U32 left = (touch_left ? before->hits : 0) + progression_.Visits(value);
        const Run merged{start, end, left + (touch_right ? later->hits : 0)};
        const auto modulus = progression_.modulus;
        const auto next_total = size_ + 1 == modulus
                                    ? U64{modulus} * progression_.count
                                    : total_ + Contribution(start, value, end, left);
        if (touch_right)
        {
            if (touch_left)
            {
                *before = merged;
                Remove(next, j, next != node);
            }
            else
            {
                *later = merged;
                if (next != node)
                {
                    Rekey(next);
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
                Add(node, i, merged);
            }
            if (next != node && next->first == value + 1)
            {
                Rekey(next); // 区間が右隣のキーまで伸びたので、キーを次の区間の始点へ戻す。
            }
        }
        ++size_;
        total_ = next_total;
    }

    void EraseAt(U32 value, Cursor where)
    {
        auto [node, i, before] = where;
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
            if (end == next)
            {
                Remove(node, i - 1);
            }
            else
            {
                *before = right;
            }
        }
        else
        {
            if (end != next)
            {
                before = Add(node, i, right) - 1; // ブロックが分かれても左右の区間は隣り合う。
            }
            *before = {start, value, left};
        }
        --size_;
        total_ = next_total;
    }

    Progression progression_;
    Block<kLocalCapacity> local_;
    U32 size_ = 0;
    Blocks blocks_;
    U64 total_ = 0;
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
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


#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

int main()
{
    std::size_t n{};
    std::uint32_t modulus{}, count{}, step{};
    verify_in >> n >> modulus >> step >> count;
    sirkit::ModularShiftMex mex(count, modulus, step);
    std::vector<std::uint32_t> offsets(n);
    std::map<std::uint32_t, std::uint32_t> frequency;
    for (auto &offset : offsets)
    {
        verify_in >> offset;
        if (frequency[offset]++ == 0)
        {
            mex.insert(offset);
        }
    }
    int queries{};
    verify_in >> queries;
    for (int q = 0; q < queries; ++q)
    {
        std::size_t index{};
        std::uint32_t value{};
        verify_in >> index >> value;
        auto &offset = offsets[index - 1];
        if (offset != value)
        {
            const auto previous = frequency.find(offset);
            if (--previous->second == 0)
            {
                frequency.erase(previous);
                mex.erase(offset);
            }
            offset = value;
            if (frequency[offset]++ == 0)
            {
                mex.insert(offset);
            }
        }
        verify_out << mex.sum() << '\n';
    }
}
