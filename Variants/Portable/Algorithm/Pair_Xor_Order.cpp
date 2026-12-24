// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Pair_Xor_Order.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/pair_xor_order.md
//
// API一覧
// PairXorOrder<T=uint64_t>(values): 符号なし整数列のコピーを整列する。固定幅でO(n+1)時間、O(n+1)領域。
// kth(k): i<jを満たす全組のvalues[i]^values[j]を重複込みで昇順に並べ、0始まりのk番目を返す。
// count_less(x): XOR値がx未満の組の個数。pair_count(): 全組の数、O(1)。
// kth(0)はO(n)時間、追加領域O(1)。一般の照会はO(n(1+B))時間・追加O(n)領域。Bは列の最小値と最大値のXORのビット幅。
// 要素数nはUINT32_MAX以下。型Tはbool以外の64ビット以下の符号なし整数。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PAIR_ORDER_SORT_DEFINED
#define SIRKIT_PAIR_ORDER_SORT_DEFINED
namespace detail {
template <class T>
bool try_pair_frequency_sort(std::vector<T> &values)
{
    // Sparse keys across many bytes can make a full radix pass expensive.
    // Try a bounded frequency table first. Failure leaves the input intact.
    struct Entry
    {
        T key;
        std::uint32_t count;
    };
    std::array<Entry, 1024> table{};
    std::array<std::size_t, 256> slots;
    std::size_t used = 0;
    const auto slot = [](T x) {
        std::uint64_t v = x;
        v ^= v >> 29;
        v *= 0x9e3779b97f4a7c15ULL;
        return v >> 54;
    };
    for (T x : values)
    {
        auto j = slot(x);
        for (unsigned probe = 0; probe < 8 && table[j].count && table[j].key != x; ++probe)
            j = (j + 1) % table.size();
        auto &entry = table[j];
        if (!entry.count)
        {
            if (used == slots.size()) return false;
            slots[used++] = j;
            entry.key = x;
        }
        else if (entry.key != x) return false;
        ++entry.count;
    }
    std::sort(slots.begin(), slots.begin() + used,
              [&](auto x, auto y) { return table[x].key < table[y].key; });
    auto dest = values.begin();
    for (std::size_t i = 0; i < used; ++i)
    {
        const auto &entry = table[slots[i]];
        dest = std::fill_n(dest, entry.count, entry.key);
    }
    return true;
}

// All callers enforce n <= UINT32_MAX. Unsigned offsets from the smallest
// key stay ordered even when subtracting across both signed endpoints.
template <class T>
void sort_pair_values(std::vector<T> &values)
{
    using U = std::make_unsigned_t<T>;
    if (std::is_sorted(values.begin(), values.end())) return;
    if (std::is_sorted(values.rbegin(), values.rend()))
    {
        std::reverse(values.begin(), values.end());
        return;
    }
    const auto n = values.size();
    if (n < 1024)
    {
        std::sort(values.begin(), values.end());
        return;
    }
    if (try_pair_frequency_sort(values)) return;
    const U low = U(*std::min_element(values.begin(), values.end()));
    U changed = 0;
    for (T x : values) changed |= U(U(x) - low);
    auto buffer = std::make_unique_for_overwrite<T[]>(n);
    T *from = values.data(), *to = buffer.get();
    for (int shift = 0; shift < std::numeric_limits<U>::digits; shift += 8)
    {
        if (!((changed >> shift) & 255)) continue;
        const auto digit = [=](T x) { return (U(U(x) - low) >> shift) & 255; };
        std::array<std::uint32_t, 256> offsets{};
        for (std::size_t j = 0; j < n; ++j) ++offsets[digit(from[j])];
        std::uint32_t total = 0;
        for (auto &x : offsets)
        {
            total += x;
            x = total - x;
        }
        for (std::size_t j = 0; j < n; ++j) to[offsets[digit(from[j])]++] = from[j];
        std::swap(from, to);
    }
    if (from != values.data()) std::copy_n(from, n, values.begin());
}
} // namespace detail
#endif

#ifndef SIRKIT_PAIR_XOR_ORDER_DEFINED
#define SIRKIT_PAIR_XOR_ORDER_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{

inline void CheckPairXorSize(std::size_t size)
{
    if (size > std::numeric_limits<std::uint32_t>::max())
    {
        throw std::length_error("PairXorOrder: too many values");
    }
}

}

template <std::unsigned_integral T = std::uint64_t>
    requires(!std::same_as<T, bool> && sizeof(T) <= sizeof(std::uint64_t))
class PairXorOrder
{
    struct Range
    {
        std::uint32_t begin, end;

        [[nodiscard]] std::uint64_t size() const
        {
            return end - begin;
        }
    };

    struct Pair
    {
        Range first, second;
    };

    struct Bucket
    {
        std::vector<Pair> pairs;
        std::uint64_t count = 0;

        void add(Range first, Range second)
        {
            if (first.size() == 0 || second.size() == 0)
            {
                return;
            }
            const auto ways = first.begin == second.begin
                                  ? PairCount(first.size())
                                  : first.size() * second.size();
            if (ways != 0)
            {
                pairs.push_back({first, second});
                count += ways;
            }
        }

        void clear()
        {
            pairs.clear();
            count = 0;
        }
    };

public:
    explicit PairXorOrder(std::vector<T> values) : values_(std::move(values))
    {
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckPairXorSize(values_.size());
        // A dominant key can hide a large number of rare keys. Sort only
        // the exceptions, then restore every occurrence at its exact rank.
        const auto n = values_.size();
        if (n >= 1024 && values_[1] == values_[n / 2 + 1] && values_[1] == values_[n - 2])
        {
            const T x = values_[1];
            values_.erase(std::remove(values_.begin(), values_.end(), x), values_.end());
            detail::sort_pair_values(values_);
            values_.insert(std::lower_bound(values_.begin(), values_.end(), x), n - values_.size(), x);
        }
        else detail::sort_pair_values(values_);
    }

    [[nodiscard]] std::uint64_t pair_count() const noexcept
    {
        return PairCount(values_.size());
    }

    [[nodiscard]] T kth(std::uint64_t k) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (k >= pair_count())
        {
            throw std::out_of_range("PairXorOrder: rank");
        }
#endif
        if (k == 0)
        {
            T best = static_cast<T>(values_[0] ^ values_[1]);
            if (best == 0) return 0;
            for (std::size_t i = 2; i < values_.size(); ++i)
                best = std::min(best, static_cast<T>(values_[i - 1] ^ values_[i]));
            return best;
        }
        return static_cast<T>(Search<true>(BitWidth(), k));
    }

    [[nodiscard]] std::uint64_t count_less(T bound) const
    {
        if (pair_count() == 0 || bound == 0)
        {
            return 0;
        }
        const int bits = BitWidth();
        if (std::bit_width(bound) > bits)
        {
            return pair_count();
        }
        return Search<false>(bits, bound);
    }

private:
    [[nodiscard]] static std::uint64_t PairCount(std::uint64_t size) noexcept
    {
        return size * (size - 1) / 2;
    }

    [[nodiscard]] int BitWidth() const
    {
        return std::bit_width(static_cast<T>(values_.front() ^ values_.back()));
    }

    [[nodiscard]] std::pair<Range, Range> Split(Range range, T bit) const
    {
        if (values_[range.begin] & bit) return {{range.begin, range.begin}, range};
        if (!(values_[range.end - 1] & bit)) return {range, {range.end, range.end}};
        auto it = std::partition_point(values_.begin() + range.begin, values_.begin() + range.end,
                                       [&](T value)
                                       {
                                           return (value & bit) == 0;
                                       });
        const auto middle = static_cast<std::uint32_t>(it - values_.begin());
        return {{range.begin, middle}, {middle, range.end}};
    }

    template <bool Select>
    std::uint64_t Finish(const Bucket &current, std::uint64_t query, int level, T prefix) const
    {
        std::vector<T> candidates;
        const int shift = std::max(0, level - 7);
        std::array<std::size_t, 256> counts{};
        if constexpr (Select)
            if (shift) candidates.reserve(current.count);
        std::uint64_t less = 0;
        for (const auto &[a, b] : current.pairs)
        {
            for (auto i = a.begin; i < a.end; ++i)
            {
                const auto start = a.begin == b.begin ? i + 1 : b.begin;
                for (auto j = start; j < b.end; ++j)
                {
                    const T x = values_[i] ^ values_[j];
                    if constexpr (Select)
                    {
                        ++counts[(x >> shift) & 255];
                        if (shift) candidates.push_back(x);
                    }
                    else less += x < query;
                }
            }
        }
        if constexpr (!Select) return less;
        std::size_t bucket = 0;
        while (query >= counts[bucket]) query -= counts[bucket++];
        if (!shift) return prefix | bucket;
        auto l = candidates.begin();
        auto r = std::remove_if(l, candidates.end(), [&](T x) { return ((x >> shift) & 255) != bucket; });
        const auto nth = l + query;
        T bit = T{1} << (shift - 1);
        while (r - l > 1 && bit)
        {
            auto mid = std::partition(l, r, [bit](T x) { return !(x & bit); });
            if (nth < mid) r = mid;
            else l = mid;
            bit >>= 1;
        }
        return *nth;
    }

    template <bool Select>
    std::uint64_t Search(int bits, std::uint64_t query) const
    {
        std::uint64_t answer = 0;
        const Range all{0, static_cast<std::uint32_t>(values_.size())};
        Bucket current, same, different;
        current.add(all, all);
        for (int level = bits - 1; level >= 0 && !current.pairs.empty(); --level)
        {
            const auto bit = static_cast<T>(T{1} << level);
            // Switch only when the number of actual pairs is linear and
            // each range pair represents few combinations on average.
            if (current.count <= values_.size() && current.count <= 8 * std::uint64_t(current.pairs.size()))
            {
                const auto result = Finish<Select>(current, query, level, static_cast<T>(answer));
                return Select ? result : answer + result;
            }
            if constexpr (!Select)
            {
                if (!(query & (std::uint64_t(bit) * 2 - 1))) break;
            }
            same.clear();
            different.clear();
            for (const auto &[first, second] : current.pairs)
            {
                const auto [a0, a1] = Split(first, bit);
                if (first.begin == second.begin)
                {
                    same.add(a0, a0);
                    same.add(a1, a1);
                    if (Select || (query & bit)) different.add(a0, a1);
                }
                else
                {
                    const auto [b0, b1] = Split(second, bit);
                    same.add(a0, b0);
                    same.add(a1, b1);
                    if (Select || (query & bit))
                    {
                        different.add(a0, b1);
                        different.add(a1, b0);
                    }
                }
            }
            const bool take_one = Select ? query >= same.count : (query & bit) != 0;
            if (take_one)
            {
                if constexpr (Select)
                {
                    query -= same.count;
                    answer |= bit;
                }
                else answer += same.count;
            }
            Bucket &next = take_one ? different : same;
            current.count = next.count;
            current.pairs.swap(next.pairs);
        }
        return answer;
    }

    std::vector<T> values_;
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
